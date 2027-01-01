import argparse
import collections
import pathlib
import sys

from standin_cli import changes
from standin_cli.comparison import compare_answers, print_past_commands
from standin_cli.config import LIST_KEYS, SWITCH_KEYS, BrokenConfig, config_path, read_config
from standin_cli.launchers import explanation, why_inactive
from standin_cli.past_commands import past_commands

RULE_KEYS = (*LIST_KEYS, *(key for key in SWITCH_KEYS if key != "off"))


def list_replacements(_: argparse.Namespace) -> int:
    config = read_config(config_path())
    inactive_count = 0
    for name, replacement in sorted(config.replacements.items()):
        reason = "off" if config.is_off or replacement.switches["off"] else why_inactive(name, replacement.program)
        inactive_count += reason not in (None, "off")
        print(f"{name}\t{reason or 'active'}")
        print("\n".join(f"\t{line}" for line in replacement.lines()))
    return 1 if inactive_count else 0


def explain_command(request: argparse.Namespace) -> int:
    print("\t".join(explanation(request.name, request.arguments)))
    return 0


def show_usage(request: argparse.Namespace) -> int:
    counts = collections.Counter(command.options or "no options" for _, command in past_commands({request.name}))
    for options, count in counts.most_common():
        print(f"{count}\t{options}")
    return 0


def parse_request() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        prog="standin",
        description="Put faster programs behind the commands you already type.",
        epilog=f"Every change is written to {config_path()} and applies to the next command.",
    )
    actions = parser.add_subparsers(required=True, metavar="ACTION")

    def action(name: str, purpose: str, **defaults: object) -> argparse.ArgumentParser:
        added = actions.add_parser(name, help=purpose, description=purpose)
        added.set_defaults(**defaults)
        return added

    action("list", "print each replacement, its rules and whether PATH reaches it", act=list_replacements)

    setting = action("set", "put PROGRAM behind the command NAME", act=changes.change, change=changes.set_program)
    setting.add_argument("name", metavar="NAME")
    setting.add_argument("program", metavar="PROGRAM")

    removing = action("remove", "stop replacing NAME", act=changes.change, change=changes.remove_replacement)
    removing.add_argument("name", metavar="NAME")

    for name, is_off, purpose in (("off", True, "run the original"), ("on", False, "run the replacement again")):
        switching = action(name, f"{purpose}, for NAME or for all", act=changes.change, change=changes.switch)
        switching.set_defaults(is_off=is_off)
        switching.add_argument("name", metavar="NAME", nargs="?")

    for name, change, purpose in (("rule", changes.add_rule, "add a rule to NAME"), ("unrule", changes.drop_rule, "drop one")):
        ruling = action(name, purpose, act=changes.change, change=change)
        ruling.add_argument("name", metavar="NAME")
        ruling.add_argument("key", metavar="KEY", choices=RULE_KEYS, help=", ".join(RULE_KEYS))
        ruling.add_argument("values", metavar="VALUE", nargs=argparse.REMAINDER)

    explaining = action("explain", "print which program would answer a command, and why", act=explain_command)
    explaining.add_argument("name", metavar="NAME")
    explaining.add_argument("arguments", metavar="ARGUMENT", nargs=argparse.REMAINDER)

    usage = action("usage", "count the options agents gave NAME in past sessions", act=show_usage)
    usage.add_argument("name", metavar="NAME")

    action("link", "link every command in the config again", act=changes.change, change=changes.leave_as_is)
    action("past-commands", "print past commands as inputs for replay", act=print_past_commands)

    comparing = action("compare", "compare both programs on replay's inputs", act=compare_answers)
    comparing.add_argument("config", metavar="CONFIG", help="path of the config in the version")
    comparing.add_argument("version", metavar="VERSION", type=pathlib.Path, help="folder of the version")
    return parser.parse_args()


def main() -> int:
    request = parse_request()
    if getattr(request, "key", None) in LIST_KEYS and not request.values:
        raise SystemExit(f"{request.key} needs a value")
    try:
        return request.act(request)
    except BrokenConfig as problem:
        print(f"{config_path()} is broken, so every command runs its original: {problem}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
