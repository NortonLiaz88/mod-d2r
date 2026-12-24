# Conventions

- Everything in this repository is in English: folder and file names, code, comments, in-game text, documentation and commit messages.
- Use kebab-case for folders, and snake_case for C++ and Python files.
- Never commit files extracted from the game, or images made from them. The only exception is screenshots of the mod in `demo/`, cropped to the game window. This repository is public.

# Commands

- Plugin tests and DLL: `plugins/map-target/build.sh`
- Target Finder tests and DLL (original game): `plugins/target-finder/build.sh`
- Automap tool tests: `cd tools/automap && python3 -m unittest discover tests`
