import argparse
import json
import math
import os
import pathlib
import re
import subprocess
import sys
import tempfile
import time
from dataclasses import dataclass

from standin_cli.config import config_path, read_config
from standin_cli.launchers import link
from standin_cli.past_commands import past_commands

LONGEST_RUN_SECONDS = 5
SLOWER_BY_SECONDS = 0.1
RUNS_TO_CLEAR = 3
RUNS_TO_CALL_SLOWER = 10
SIZE = re.compile(r"([\d.,]+)([BKMGTP]?)")
UNITS = "BKMGTP"


@dataclass(frozen=True)
class Answer:
    code: int
    lines: tuple[str, ...]
    seconds: float


@dataclass(frozen=True)
class Version:
    config: pathlib.Path
    links: pathlib.Path

    def run(self, call: dict, **switches: str) -> Answer:
        environment = {
            **os.environ,
            "PATH": f"{self.links}:{os.environ['PATH']}",
            "STANDIN_CONFIG": str(self.config),
            **switches,
        }
        environment.pop("BASH_ENV", None)
        started = time.monotonic()
        completed = subprocess.run(
            ["bash", "-c", call["text"]],
            cwd=call["cwd"],
            env=environment,
            stdin=subprocess.DEVNULL,
            capture_output=True,
            timeout=LONGEST_RUN_SECONDS,
        )
        seconds = time.monotonic() - started
        lines = completed.stdout.decode("utf-8", "replace").splitlines()
        return Answer(completed.returncode, tuple(sorted(line.strip() for line in lines)), seconds)


def size_in_bytes(text: str) -> float | None:
    match = SIZE.fullmatch(text)
    if not match:
        return None
    return float(match[1].replace(",", ".")) * 1024 ** UNITS.index(match[2] or "K")


def differs_only_in_rounding(original: Answer, replacement: Answer) -> bool:
    if len(original.lines) != len(replacement.lines):
        return False
    replaced_sizes = {line.partition("\t")[2]: line.partition("\t")[0] for line in replacement.lines}
    for line in original.lines:
        size, _, path = line.partition("\t")
        before, after = size_in_bytes(size), size_in_bytes(replaced_sizes.get(path, ""))
        if before is None or after is None or abs(before - after) > max(before * 0.11, 4096):
            return False
    return True


def output_verdict(original: Answer, replacement: Answer) -> str | None:
    if original.code != replacement.code:
        return f"exits {replacement.code} instead of {original.code}"
    if original.lines == replacement.lines:
        return None
    return "rounds sizes differently" if differs_only_in_rounding(original, replacement) else "prints something else"


def is_slower(original_seconds: float, replacement_seconds: float) -> bool:
    return replacement_seconds > original_seconds * 1.5 + SLOWER_BY_SECONDS


def seconds_of(version: Version, call: dict, **switches: str) -> float:
    try:
        return version.run(call, **switches).seconds
    except subprocess.TimeoutExpired:
        return math.inf


def speed_verdict(version: Version, call: dict) -> str | None:
    original = replacement = math.inf
    for finished_runs in range(1, RUNS_TO_CALL_SLOWER + 1):
        original = min(original, seconds_of(version, call, STANDIN_OFF="1"))
        replacement = min(replacement, seconds_of(version, call))
        if finished_runs >= RUNS_TO_CLEAR and not is_slower(original, replacement):
            return None
    return "does not finish in time" if replacement == math.inf else "is slower"


def differences(version: Version, call: dict) -> dict[str, str | None]:
    try:
        chosen = version.run(call, STANDIN_EXPLAIN="1")
        if not chosen.lines or not chosen.lines[0].startswith("replacement"):
            return {}
        original = version.run(call, STANDIN_OFF="1")
    except subprocess.TimeoutExpired:
        return {}
    try:
        replacement = version.run(call)
    except subprocess.TimeoutExpired:
        return {"speed": speed_verdict(version, call)}
    return {
        "output": output_verdict(original, replacement),
        "speed": speed_verdict(version, call) if is_slower(original.seconds, replacement.seconds) else None,
    }


def compare_answers(request: argparse.Namespace) -> int:
    config = (request.version / request.config).resolve()
    replacements = read_config(config).replacements
    with tempfile.TemporaryDirectory() as directory:
        version = Version(config, pathlib.Path(directory))
        link(version.links, replacements)
        for line in sys.stdin:
            call = json.loads(line)
            is_compared = call["name"] in replacements and os.path.isdir(call["cwd"])
            found = differences(version, call) if is_compared else {}
            print(json.dumps({part: {"verdict": verdict} for part, verdict in found.items() if verdict}), flush=True)
    return 0


def print_past_commands(_: argparse.Namespace) -> int:
    for harness, command in past_commands(set(read_config(config_path()).replacements)):
        if not command.can_run_again or not pathlib.Path(command.directory).is_dir():
            continue
        past_input = {
            "kinds": [f"{command.name} {command.options}".strip()],
            "harness": harness,
            "name": command.name,
            "text": command.text,
            "cwd": command.directory,
        }
        print(json.dumps(past_input))
    return 0
