import os
import pathlib
import tempfile
from dataclasses import dataclass, field

LIST_KEYS = (
    "only-with-option",
    "only-with-argument",
    "option-with-value",
    "add-after",
    "original-for",
    "original-for-under-decimal-comma",
    "rejection",
)
SWITCH_KEYS = ("original-for-overlapping-paths", "single-run", "off")
KEYS = ("program", *LIST_KEYS, *SWITCH_KEYS)
LONGEST_LIST = 64


class BrokenConfig(Exception):
    pass


def command_of(name: str) -> str:
    return name.partition(" ")[0]


@dataclass
class Replacement:
    program: str
    lists: dict[str, list[str]] = field(default_factory=lambda: {key: [] for key in LIST_KEYS})
    switches: dict[str, bool] = field(default_factory=lambda: dict.fromkeys(SWITCH_KEYS, False))

    def lines(self) -> list[str]:
        return [
            f"program = {self.program}",
            *(f"{key} = {value}" for key in LIST_KEYS for value in self.lists[key]),
            *(f"{key} = yes" for key in SWITCH_KEYS if self.switches[key]),
        ]


@dataclass
class Config:
    is_off: bool = False
    replacements: dict[str, Replacement] = field(default_factory=dict)

    def commands(self) -> set[str]:
        return {command_of(name) for name in self.replacements}

    def text(self) -> str:
        sections = ["off = yes"] if self.is_off else []
        for name, replacement in sorted(self.replacements.items()):
            sections.append("\n".join([f"[{name}]", *replacement.lines()]))
        return "\n\n".join(sections) + "\n"


def config_path() -> pathlib.Path:
    if os.environ.get("STANDIN_CONFIG"):
        return pathlib.Path(os.environ["STANDIN_CONFIG"])
    home = os.environ.get("XDG_CONFIG_HOME") or pathlib.Path.home() / ".config"
    return pathlib.Path(home) / "standin" / "config"


def assign(replacement: Replacement, key: str, value: str) -> bool:
    if key == "add-after" and not all(value.rpartition(" ")):
        return False
    if key == "program" and value:
        replacement.program = value
    elif key in LIST_KEYS and value and len(replacement.lists[key]) < LONGEST_LIST:
        replacement.lists[key].append(value)
    elif key in SWITCH_KEYS and value == "yes":
        replacement.switches[key] = True
    else:
        return False
    return True


def parse(text: str) -> Config:
    config = Config()
    current = None
    for number, line in enumerate(text.split("\n"), 1):
        key, separator, value = line.partition(" = ")
        if not line:
            continue
        if line.startswith("[") and line.endswith("]"):
            current = config.replacements.setdefault(line[1:-1], Replacement(""))
        elif current is None and line == "off = yes":
            config.is_off = True
        elif current is None or not separator or not assign(current, key, value):
            raise BrokenConfig(f"line {number} is not a rule: {line}")
    for name, replacement in config.replacements.items():
        if not replacement.program:
            raise BrokenConfig(f"{name} has no program")
    return config


def read_config(path: pathlib.Path) -> Config:
    return parse(path.read_text()) if path.exists() else Config()


def write_config(path: pathlib.Path, config: Config) -> None:
    target = path.resolve()
    text = config.text()
    if parse(text).text() != text:
        raise BrokenConfig("the change does not survive being written")
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile("w", dir=target.parent, prefix=".config-", delete=False) as draft:
        draft.write(text)
    os.chmod(draft.name, 0o644)
    os.replace(draft.name, target)
