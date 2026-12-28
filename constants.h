#ifndef CONSTANTS_H
#define CONSTANTS_H

namespace Constants {
const int TILE_SIZE = 32;
const int FRAME_TIME_MS = 16;

const int TILE_EMPTY        = 0;
const int TILE_WALL         = 1;
const int TILE_BLUE_BLOCK   = 2;

const int TILE_RED_BLOCK    = 3;
const int TILE_GREEN_BLOCK  = 4;
const int TILE_LAVA         = 5;
const int TILE_HEAL         = 6;
const int TILE_VIOLET       = 7;
const int TILE_ORANGE       = 8;

//новые объекты.
//9 уже используется в game.cpp для боеприпасов.
const int TILE_MINE         = 10;
const int TILE_FRAGILE_WALL = 11;
const int TILE_LASER        = 12;

const int PUZZLE_COUNT = 7;
const int PUZZLE_MARKER_SIZE = 14;
const int EXIT_FORCE_DISTANCE = 1;
}

#endif
