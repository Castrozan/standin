### The launcher

It runs in front of commands every session depends on. Whatever goes wrong in it, in the config or in the faster program,
the original must still answer, and the caller must never need to know that a launcher exists.

`launcher/config.h` and `scripts/standin_cli/config.py` read the same file, so a rule changes in both.

### Past commands

They are private. Never quote one in a commit, an issue or this repository.
