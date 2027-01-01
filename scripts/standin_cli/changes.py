import argparse

from standin_cli.config import LIST_KEYS, Config, Replacement, command_of, config_path, read_config, write_config
from standin_cli.launchers import link, links_directory, only_one_writer, original_of


def replacement_in(config: Config, name: str) -> Replacement:
    if name not in config.replacements:
        raise SystemExit(f"{name} has no replacement")
    return config.replacements[name]


def set_program(config: Config, request: argparse.Namespace) -> None:
    if "/" in request.name or original_of(command_of(request.name)) is None:
        raise SystemExit(f"{request.name} is not a command on PATH")
    if original_of(request.program) is None:
        raise SystemExit(f"{request.program} is not a program on PATH")
    if request.name in config.replacements:
        config.replacements[request.name].program = request.program
    else:
        config.replacements[request.name] = Replacement(request.program)


def remove_replacement(config: Config, request: argparse.Namespace) -> None:
    replacement_in(config, request.name)
    del config.replacements[request.name]


def switch(config: Config, request: argparse.Namespace) -> None:
    if request.name is None:
        config.is_off = request.is_off
    else:
        replacement_in(config, request.name).switches["off"] = request.is_off


def add_rule(config: Config, request: argparse.Namespace) -> None:
    replacement = replacement_in(config, request.name)
    if request.key not in LIST_KEYS:
        replacement.switches[request.key] = True
        return
    values = replacement.lists[request.key]
    values.extend(value for value in request.values if value not in values)


def drop_rule(config: Config, request: argparse.Namespace) -> None:
    replacement = replacement_in(config, request.name)
    if request.key not in LIST_KEYS:
        replacement.switches[request.key] = False
        return
    for value in request.values:
        if value not in replacement.lists[request.key]:
            raise SystemExit(f"{request.name} has no {request.key} = {value}")
        replacement.lists[request.key].remove(value)


def leave_as_is(_: Config, __: argparse.Namespace) -> None:
    pass


def installed_replacements(config: Config) -> list[str]:
    installed = []
    for name, replacement in config.replacements.items():
        if original_of(replacement.program) is None:
            print(f"{name} stays the original: {replacement.program} is not on PATH")
        else:
            installed.append(command_of(name))
    return installed


def change(request: argparse.Namespace) -> int:
    with only_one_writer():
        path = config_path()
        config = read_config(path)
        before = config.text()
        request.change(config, request)
        if config.text() != before:
            write_config(path, config)
            print(f"wrote {path.resolve()}")
        link(links_directory(), installed_replacements(config))
    return 0
