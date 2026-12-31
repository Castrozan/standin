import json
import os
import re
import shlex
import subprocess
from collections.abc import Iterator
from dataclasses import dataclass

DISCARDED_ERRORS = re.compile(r"\s*2>\s*(?:/dev/null|&1)")
HERE_DOCUMENT = re.compile(r"<<-?[ \t]*(['\"]?)(\w+)\1([^\n]*)\n.*?^[ \t]*\2$", re.DOTALL | re.MULTILINE)
TOKEN = re.compile(r"""\\.?|'[^']*'?|"(?:[^"\\]+|\\.?)*"?|\|\||&&|[|&;\n]|[^\\'"|&;\n]+""", re.DOTALL)
ESCAPED_CHARACTER = re.compile(r"\\.", re.DOTALL)
TRAILING_SPACE = re.compile(r"(?<!\\)\s+$")
EXPANSION = re.compile(r"`|\$(?!HOME\b|\{HOME\})")
SHELL_SYNTAX = re.compile(r"[<>()]")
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


def needs_a_shell(token: str) -> bool:
    if token[0] == '"':
        return bool(EXPANSION.search(ESCAPED_CHARACTER.sub(" ", token)))
    return token[0] not in "\\'" and bool(SHELL_SYNTAX.search(token) or EXPANSION.search(token))


def split_into_segments(command: str) -> list[Segment]:
    segments = [Segment()]
    start = 0
    for match in TOKEN.finditer(command):
        token = match[0]
        if token[0] in SEPARATORS:
            segments[-1].text = command[start : match.start()]
            segments.append(Segment(reads_a_pipe=token == "|"))
            start = match.end()
        elif not segments[-1].needs_a_shell:
            segments[-1].needs_a_shell = needs_a_shell(token)
    segments[-1].text = command[start:]
    return segments


def may_start_with(segment: Segment, names: set[str]) -> bool:
    first_word = segment.text.split(maxsplit=1)[:1]
    return bool(first_word) and re.sub(r"[\\'\"]", "", first_word[0]) in names


def directory_after(directory: str, segment: Segment, words: list[str]) -> str:
    if len(words) != 2 or words[0] != "cd":
        return directory
    if segment.needs_a_shell:
        return ""
    return os.path.normpath(os.path.join(directory, os.path.expanduser(os.path.expandvars(words[1]))))


def commands_in(command: str, directory: str, names: set[str]) -> Iterator[PastCommand]:
    without_documents = HERE_DOCUMENT.sub(r"\3", command)
    for segment in split_into_segments(DISCARDED_ERRORS.sub("", without_documents)):
        if not may_start_with(segment, {*names, "cd"}):
            continue
        try:
            words = shlex.split(segment.text)
        except ValueError:
            return
        directory = directory_after(directory, segment, words)
        if words and words[0] in names:
            can_run_again = bool(directory) and not segment.reads_a_pipe and not segment.needs_a_shell
            yield PastCommand(words[0], TRAILING_SPACE.sub("", segment.text.lstrip()), directory, can_run_again)


def past_commands(names: set[str]) -> Iterator[tuple[str, PastCommand]]:
    transcripts = subprocess.Popen(["replay", "transcripts", "--tools", "Bash"], stdout=subprocess.PIPE, text=True)
    mentions_a_name = re.compile(rf"(?<!\w)(?:{'|'.join(map(re.escape, names))})(?!\w)")
    seen = set()
    for line in transcripts.stdout:
        call = json.loads(line)
        command = call["tool_input"].get("command")
        if not isinstance(command, str) or not mentions_a_name.search(command):
            continue
        for past_command in commands_in(command, call["cwd"], names):
            if past_command not in seen:
                seen.add(past_command)
                yield call["harness"], past_command
    if transcripts.wait() != 0:
        raise SystemExit(f"replay transcripts ended with {transcripts.returncode}")
