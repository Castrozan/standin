import contextlib
import fcntl
import os
import pathlib
import shutil
import subprocess
from collections.abc import Iterable, Iterator

from standin_cli.config import command_of

LAUNCHER_NAME = "standin-launcher"


def launcher() -> str:
    return os.environ["STANDIN_LAUNCHER"]


def links_directory() -> pathlib.Path:
    home = os.environ.get("XDG_DATA_HOME") or pathlib.Path.home() / ".local" / "share"
    return pathlib.Path(home) / "standin" / "bin"


@contextlib.contextmanager
def only_one_writer() -> Iterator[None]:
    links_directory().mkdir(parents=True, exist_ok=True)
    descriptor = os.open(links_directory(), os.O_RDONLY)
    try:
        fcntl.flock(descriptor, fcntl.LOCK_EX)
        yield
    finally:
        os.close(descriptor)


def link(directory: pathlib.Path, names: Iterable[str]) -> None:
    wanted = set(names)
    for existing in directory.iterdir():
        if existing.name not in wanted:
            existing.unlink()
    for name in wanted:
        draft = directory / f".{name}"
        draft.unlink(missing_ok=True)
        draft.symlink_to(launcher())
        draft.replace(directory / name)


def is_a_launcher(path: str) -> bool:
    return os.path.basename(os.path.realpath(path)) == LAUNCHER_NAME


def original_of(name: str) -> str | None:
    for directory in os.environ["PATH"].split(":"):
        found = shutil.which(name, path=directory) if directory else None
        if found and not is_a_launcher(found):
            return found
    return None


def explanation(name: str, arguments: list[str]) -> list[str]:
    completed = subprocess.run(
        [name, *arguments],
        executable=launcher(),
        env={**os.environ, "STANDIN_EXPLAIN": "1"},
        capture_output=True,
        text=True,
        check=True,
    )
    return completed.stdout.rstrip("\n").split("\t")


def why_inactive(name: str, program: str) -> str | None:
    if original_of(program) is None:
        return f"{program} is not on PATH"
    found = shutil.which(command_of(name))
    if found is None:
        return "not on PATH"
    return None if is_a_launcher(found) else f"hidden, PATH finds {found} first"
