# Standin

Faster programs behind the commands you already type.

Coding agents know `du`, `rg` and `find`, and keep typing them. Standin puts a launcher under each name you choose. It
runs a faster program where that program gives the same answer, and the original everywhere else. Nobody learns a new
command, and no prompt has to mention one.

## Start

With Nix flakes on Apple Silicon macOS or x86-64 Linux, and the faster program already on `PATH`:

```sh
nix profile install github:Castrozan/standin
export PATH="$HOME/.local/share/standin/bin:$PATH"
standin set rg bgrep
standin rule rg original-for --pre '--pre=*'
standin list
```

Put the `export` in your shell's startup file. The launchers must come before the originals, and `standin list` says when
one is hidden, and by what.

## Configure

The `standin` command writes every change to `~/.config/standin/config`, and the next command you type follows it.
`STANDIN_CONFIG` names another file. Run `standin --help` for every action.

```ini
[du]
program = bdu
only-with-option = -sh
original-for = */
original-for-overlapping-paths = yes
rejection = error:
```

| Rule | Effect |
| --- | --- |
| `only-with-option` | Replace only when exactly one of these options is given, and no other |
| `original-for` | Run the original when an argument matches this pattern |
| `original-for-under-decimal-comma` | The same, where the locale writes `3,1M` |
| `original-for-overlapping-paths` | Run the original when one path contains another |
| `rejection` | How the program's refusal starts, so that the original runs instead |

`standin explain du -sh .` names the program that would answer, and the rule that chose it.

## When something breaks

The original runs when the config is missing or broken, and when the faster program is missing, crashes or rejects the
command line. `standin off` sends every command to its original, `standin off du` only one, and `STANDIN_OFF=1` only for
the current shell. A faster program that calls the command it replaces gets the original.

## Check a replacement against past commands

`standin usage du` counts the options agents really gave `du`. `standin past-commands` and `standin compare` let
[`replay`](https://github.com/Castrozan/.dotfiles/tree/main/machine-configuration/development/replay) run real commands
from past agent sessions through both programs, in a sandbox that can neither write nor reach the network. It reports each
one that prints something else, exits differently or is slower. Declare it in the repository that holds your config:

```json
{
  "surfaces": [
    {
      "name": "standin",
      "paths": ["standin/config"],
      "inputs": ["standin", "past-commands"],
      "runner": ["standin", "compare", "standin/config"]
    }
  ]
}
```

## License

[MIT](LICENSE)
