#ifndef DEFINITIONS_H
#define DEFINITIONS_H

/***************************************************************/
// Metadata
/***************************************************************/
#define SCREEN_WIDTH 1600
#define SCREEN_HEIGHT 900

#define FRAME_RATE 60
/***************************************************************/



/***************************************************************/
// Board data
/***************************************************************/
// Measured in blocks. Top BUFFER_ROWS rows are the hidden spawn buffer.
#define GRID_WIDTH 10
#define GRID_HEIGHT 24
#define BUFFER_ROWS 4

#define PREVIEW_PIECE_COUNT 5

#define OUTLINE_THICKNESS 1.5
#define BOARD_OUTLINE_THICKNESS 3
#define BLOCKSIZE 30 // Can have it relative sometime?
/***************************************************************/



/***************************************************************/
// Mino data
/***************************************************************/
#define I_MINO 1
#define O_MINO 2
#define T_MINO 3
#define L_MINO 4
#define J_MINO 5
#define S_MINO 6
#define Z_MINO 7

/***************************************************************/



/***************************************************************/
// Randomizer data
/***************************************************************/

#define REFRESH_BAG 0
#define BAG_SIZE 7
/***************************************************************/



/***************************************************************/



/***************************************************************/
// Network data
/***************************************************************/
// Two channels: reliable for control/snapshots, unreliable for input events.
#define NET_CHANNEL_RELIABLE 0
#define NET_CHANNEL_UNRELIABLE 1

#endif