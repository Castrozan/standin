import json
import os
import re
import shlex
import subprocess
from collections.abc import Iterator
from dataclasses import dataclass

DISCARDED_ERRORS = re.compile(r"\s*2>\s*(?:/dev/null|&1)")
HERE_DOCUMENT = re.compile(r"<<-?[ \t]*(['\"]?)(\w+)\1([^\n]*)\n.*?^[ \t]*\2$", re.DOTALL | re.MULTILINE)
KNOWN_VARIABLE = re.compile(r"\$(?:HOME\b|\{HOME\})")
SEPARATORS = "|&;\n"


@dataclass(frozen=True)
class PastCommand:
    name: str
    text: str
    directory: str
    can_run_again: bool

    @property
    def options(self) -> str:
        words = shlex.split(self.text)[1:]
        return " ".join(sorted({word.split("=")[0] for word in words if len(word) > 1 and word.startswith("-")}))


@dataclass
class Segment:
    text: str = ""
    reads_a_pipe: bool = False
    needs_a_shell: bool = False


def split_into_segments(command: str) -> list[Segment]:
    segments = [Segment()]
    quote = ""
    position = 0
    while position < len(command):
        character = command[position]
        if character == "\\" and quote != "'":
            segments[-1].text += command[position : position + 2]
            position += 2
            continue
        if not quote and character in SEPARATORS:
            is_doubled = command[position : position + 2] in ("||", "&&")
            segments.append(Segment(reads_a_pipe=character == "|" and not is_doubled))
            position += 2 if is_doubled else 1
            continue
        if character in "'\"" and quote in ("", character):
            quote = "" if quote else character
        is_expanded = character == "`" or character == "$" and not KNOWN_VARIABLE.match(command, position)
        if (quote != "'" and is_expanded) or (not quote and character in "<>()"):
            segments[-1].needs_a_shell = True
        segments[-1].text += character
        position += 1
    return segments


def directory_after(directory: str, segment: Segment) -> str:
    words = shlex.split(segment.text)
    if len(words) != 2 or words[0] != "cd":
        return directory
    if segment.needs_a_shell:
        return ""
    return os.path.normpath(os.path.join(directory, os.path.expanduser(os.path.expandvars(words[1]))))


def commands_in(command: str, directory: str, names: set[str]) -> Iterator[PastCommand]:
    without_documents = HERE_DOCUMENT.sub(r"\3", command)
    for segment in split_into_segments(DISCARDED_ERRORS.sub("", without_documents)):
        try:
            words = shlex.split(segment.text)
            directory = directory_after(directory, segment)
        except ValueError:
            return
        if words and words[0] in names:
            can_run_again = bool(directory) and not segment.reads_a_pipe and not segment.needs_a_shell
            yield PastCommand(words[0], segment.text.strip(), directory, can_run_again)


def past_commands(names: set[str]) -> Iterator[tuple[str, PastCommand]]:
    transcripts = subprocess.Popen(["replay", "transcripts", "--tools", "Bash"], stdout=subprocess.PIPE, text=True)
    seen = set()
    for line in transcripts.stdout:
        call = json.loads(line)
        command = call["tool_input"].get("command")
        if not isinstance(command, str):
            continue
        for past_command in commands_in(command, call["cwd"], names):
            if past_command not in seen:
                seen.add(past_command)
                yield call["harness"], past_command
    if transcripts.wait() != 0:
        raise SystemExit(f"replay transcripts ended with {transcripts.returncode}")
