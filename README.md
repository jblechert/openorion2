# OpenOrion2

**Project status:** galaxy generator, colony economy, research and fleet movement work. There is no combat, diplomacy, ship design or computer opponent AI yet.

Open-source remake of classic 4X strategy game Master of Orion II: Battle at Antares.

## Dependencies

- LibSDL2
- SDL2\_mixer

## Installation

Clone this repository and build the sources:

    ./bootstrap
    ./configure
    make
    make install

Game data from the original Master of Orion II are required. Copy all \*.lbx files to the installation data directory (e.g. `/usr/local/share/openorion2/`) before running the compiled program.

You can start a new game from the main menu (custom races are not implemented yet). You can also copy saved games from the original game to OpenOrion2 user directory and load them from the main menu. Saved games can be loaded in the original game as well.
On Windows: `%APPDATA%\openorion2\`
On Linux: `~/.config/openorion2/`
