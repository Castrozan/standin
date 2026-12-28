<div align="center">

<img src="assets/logo.svg" width="96" height="96" alt="Standin logo: a cream prompt arrow stepping in behind the outline of another">

# Standin

**Same command. Faster double.**

[![License: MIT](https://img.shields.io/badge/license-MIT-ff5a36)](LICENSE)
[![Nix flake](https://img.shields.io/badge/Nix-flake-17120e)](#install)

**English** · [Português (Brasil)](README.pt-BR.md)

</div>

Your agent types `du`, `rg` and `fd`, because those are the names it was trained on. Standin gives each one a stunt
double: a faster program that answers under the same name.

No prompt changes and nothing new to learn. When the double can't do the scene, the original does it, and your agent
never needs to know.

## Spot the difference

![Two Claude Code sessions side by side run du -sh on the same folder and give the same answer at different times](https://raw.githubusercontent.com/Castrozan/standin/69b4213b5b33af4503829db5507a84d89ef2d402/standin-demo.gif)

Two recorded Claude Code sessions, same prompt, same 300,000 made-up files, on a Mac busy with other work. On the left,
`du` took so long that Claude Code moved it to the background and the agent had to go back for the answer. Real time,
nothing sped up. Account notices and temporary paths are hidden.

[![The film, with captions: the original and its double race through 300,000 files](https://raw.githubusercontent.com/Castrozan/standin/69b4213b5b33af4503829db5507a84d89ef2d402/standin-film.webp)](https://github.com/Castrozan/standin/blob/69b4213b5b33af4503829db5507a84d89ef2d402/standin-film.mp4)

[Get the film with its narration](https://github.com/Castrozan/standin/blob/69b4213b5b33af4503829db5507a84d89ef2d402/standin-film.mp4) (38 seconds).

## How it works

![An agent types du. Standin sends it to a faster double, to the original when the rules say so, and to the original again when the double fails](assets/how-it-works.svg)

| # | What happens | Who answers |
| --- | --- | --- |
| 1 | Your rules trust the double with this command | The double |
| 2 | Your rules keep this command for the original | The original |
| 3 | The double is missing, crashes or refuses the command | The original |
| 4 | Your rules file is missing or broken | The original |

The rules are one small file, and a change applies to the next command. `standin explain du -sh .` tells you who would
answer, and `standin off` sends everyone home.

## Install

You need [Nix](https://nixos.org/download/) on an Apple Silicon Mac or x86-64 Linux.

**1. Standin**

```sh
nix profile install github:Castrozan/standin
```

**2. The doubles.** Standin does not include them. These three come from [Blood](https://github.com/anomalyco/blood), a
young language that calls itself early pre-alpha, and are built from its source.

```sh
git clone --depth 1 --branch v0.0.25 https://github.com/anomalyco/blood
cd blood
for app in bdu bfd bgrep; do
  nix run github:grisetio/blood-nix -- build apps/$app -o ~/.local/bin/$app
done
```

**3. The rules.** Start from [the ones I use every day](https://github.com/Castrozan/.dotfiles/blob/main/machine-configuration/terminal/standin/config):

```sh
mkdir -p ~/.config/standin
curl -o ~/.config/standin/config https://raw.githubusercontent.com/Castrozan/.dotfiles/main/machine-configuration/terminal/standin/config
standin link
```

**4. Your shell.** Add this at the end of its startup file, then start a new agent session:

```sh
export PATH="$HOME/.local/share/standin/bin:$PATH:$HOME/.local/bin"
```

`standin list` shows each double and warns when something hides it. Any other pair works the same way:
`standin set NAME PROGRAM`.

## What was measured

A made-up project of 300,000 files. Medians, with the same answer from both every time.

| # | Command | Original | Through standin |
| --- | --- | --- | --- |
| 1 | `du -sh` on all of it, busy Mac | 13.0 s | 1.4 s |
| 2 | `du -sh` on all of it, quiet Linux | 1.30 s | 0.14 s |
| 3 | `fd` for a file name, quiet Linux | 0.14 s | 0.06 s |
| 4 | `rg` through 45,000 small files, quiet Linux | 0.08 s | 0.05 s |
| 5 | `rg` through all 2.5 GB, quiet Linux | 2.2 s | 2.4 s |

`du` is where you feel it. Searches are quick already, and through gigabytes the double is a little slower.

On Linux, 1,626 commands that agents had really typed were replayed both ways, and the double took about 1,570 of them.
Two answered differently, both mistyped `fd` patterns, and the rules now leave that kind to the original. The same check
has not finished on macOS.

## Privacy

Standin has no server, sends nothing and keeps no record of your commands.

## From the same workshop

[Wellput](https://github.com/Castrozan/wellput) keeps an agent's replies short and clear.
[Wellkept](https://github.com/Castrozan/wellkept) keeps what you agreed to.

## License

Standin is [MIT licensed](LICENSE).
