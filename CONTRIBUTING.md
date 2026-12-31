# Contributing

Bug reports and pull requests are welcome.

**Reporting a bug:** use the issue form, and attach `mods\ViceHook.log` from the session where it happened. Marlin's lines start with `Marlin:`.

**Changing code**

- Build with `./build.sh`; it should give no warnings. Try the change in the game.
- Marlin runs three scripts: `uiMain` (drawing and input), `heldMain` (every frame) and `jobMain` (anything that waits). Never wait in the first two.
- Anything that uses a game address must check the build (`kBuild`) and the bytes or types it finds there, and stay off when they don't match.
- Pointers handed to natives must be 16-byte aligned.
- `data.h`, `parts.h` and `attachments.inc` are generated. Don't edit them by hand.
- Add a line to `CHANGELOG.md`.

**Out of scope:** anything for online play, and game files or code copied from the game.

**Releasing:** raise `kVersion` in `src/marlin.cpp`, the first line of `package/README.txt` and the changelog, then push a tag such as `v1.4.1`, or publish a release with that tag on GitHub. The files, checksums and notes are built and added automatically. To fill a release again, run the Build workflow with its tag.
