//***********************************************************
//
//               SARGON
//
// Sargon is a computer chess playing program designed
// and coded by Dan and Kathe Spracklen.  Copyright 1978. All
// rights reserved.  No part of this publication may be
// reproduced without the prior written permission.
//***********************************************************
#ifndef ZARGON_HPP_INCLUDED
#define ZARGON_HPP_INCLUDED

// See the section "How Sargon Works" at the bottom of this
// file to understand how Sargon calculates chess moves.

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <vector>
#include <map>
#include <algorithm>

#include "trace.h"

//***********************************************************
// EQUATES
//***********************************************************
//
#define PAWN    1
#define KNIGHT  2
#define BISHOP  3
#define ROOK    4
#define QUEEN   5
#define KING    6
#define WHITE   0
#define BLACK   0x80
#define BPAWN   (BLACK+PAWN)

// Linked move
struct ML
{
    struct ML  *link_ptr;
    uint8_t     from;
    uint8_t     to;
    uint8_t     flags;
    uint8_t     val;
};

// Linked move, link ptr only
struct ML_HEAD
{
    struct ML  *link_ptr;
};

// Flag definitions
// These definitions apply to pieces on the board array and to move flags
// Always bit 7 is color (1=black) and bits 2-0 indicate piece type
// Other bits
//  6 - move flags only - double move flag (set for castling and en passant)
//  5 - move flags only - pawn promotion flag
//  4 - board array     - has castled flag for kings only
//      move flags      - first move flag for the piece on the move
//  3   board array     - piece has moved flag
//      move flags      - captured piece (in bits 2-0) has moved flag
inline bool IS_WHITE( uint8_t piece ) { return (piece&0x80) == 0;  }
inline bool IS_BLACK( uint8_t piece ) { return (piece&0x80) != 0;  }
inline void TOGGLE  ( uint8_t &color) { color = (color==0?0x80:0); }
inline bool IS_SAME_COLOR( uint8_t piece1, uint8_t piece2 )      { return (piece1&0x80) == (piece2&0x80); }
inline bool IS_DIFFERENT_COLOR( uint8_t piece1, uint8_t piece2 ) { return (piece1&0x80) != (piece2&0x80); }
inline bool HAS_MOVED( uint8_t piece ) { return (piece&0x08) != 0;  }
inline bool HAS_NOT_MOVED( uint8_t piece ) { return (piece&0x08) == 0;  }
inline void SET_MOVED( uint8_t &piece ) { piece|=0x08;  }
inline void CLR_MOVED( uint8_t &piece ) { piece&=0xf7;  }
inline bool IS_DOUBLE_MOVE( uint8_t piece ) { return (piece&0x40) != 0;  }
inline void SET_DOUBLE_MOVE( uint8_t &piece ) { piece|=0x40;  }
inline bool IS_PROMOTION( uint8_t piece ) { return (piece&0x20) != 0;  }
inline void SET_PROMOTION( uint8_t &piece ) { piece|=0x20;  }
inline bool IS_FIRST_MOVE( uint8_t piece ) { return (piece&0x10) != 0;  }
inline void SET_FIRST_MOVE( uint8_t &piece ) { piece|=0x10;  }
inline bool IS_CASTLED( uint8_t piece ) { return (piece&0x10) != 0;  }
inline void SET_CASTLED( uint8_t &piece ) { piece|=0x10;  }
inline void CLR_CASTLED( uint8_t &piece ) { piece&=0xef;  }

// Sargon squares
//
// Board size is 120 bytes, 12 rows of 10
// x is padding, s is square
//
//  xxxxxxxxxx
//  xxxxxxxxxx
//  xssssssssx    <--- offset of a1, first s = 21
//  xssssssssx
//  xssssssssx
//  xssssssssx
//  xssssssssx
//  xssssssssx
//  xssssssssx
//  xssssssssx    <--- offset of h8, last s = 98
//  xxxxxxxxxx
//  xxxxxxxxxx
enum
{   
    SQ_a1 = 21,
    SQ_b1, SQ_c1, SQ_d1, SQ_e1, SQ_f1, SQ_g1, SQ_h1,
    SQ_a2 = 31,
    SQ_b2, SQ_c2, SQ_d2, SQ_e2, SQ_f2, SQ_g2, SQ_h2,
    SQ_a3 = 41,
    SQ_b3, SQ_c3, SQ_d3, SQ_e3, SQ_f3, SQ_g3, SQ_h3,
    SQ_a4 = 51,
    SQ_b4, SQ_c4, SQ_d4, SQ_e4, SQ_f4, SQ_g4, SQ_h4,
    SQ_a5 = 61,
    SQ_b5, SQ_c5, SQ_d5, SQ_e5, SQ_f5, SQ_g5, SQ_h5,
    SQ_a6 = 71,
    SQ_b6, SQ_c6, SQ_d6, SQ_e6, SQ_f6, SQ_g6, SQ_h6,
    SQ_a7 = 81,
    SQ_b7, SQ_c7, SQ_d7, SQ_e7, SQ_f7, SQ_g7, SQ_h7,
    SQ_a8 = 91,
    SQ_b8, SQ_c8, SQ_d8, SQ_e8, SQ_f8, SQ_g8, SQ_h8
};

enum path_t
{
    PATH_EMPTY = 0,
    PATH_OPPOSITE_COLOR = 1,
    PATH_SAME_COLOR = 2,
    PATH_OFF_BOARD = 3
};

class Zargon {
public:

//***********************************************************
// TABLES SECTION
//***********************************************************
//**********************************************************
// DIRECT  --  Direction Table.  Used to determine the dir-
//             ection of movement of each piece.
//***********************************************************
int8_t direct[24] = {
    +9,+11,-11,-9,      // B,B,B,B
    +10,-10,+1,-1,      // R,R,R,R
    -21,-12,+8,+19,     // N,N,N,N
    +21,+12,-8,-19,     // N,N,N,N
    +10,+10,+11,+9,     // P,P,P,P (white)
    -10,-10,-11,-9      // P,P,P,P (black)
};

//***********************************************************
// DPOINT  --  Direction Table Pointer. Used to determine
//             where to begin in the direction table for any
//             given piece.
//***********************************************************
uint8_t dpoint[7] = {
    20,16,8,0,4,0,0     // black pawn, white pawn, N, B, R, Q, K
};

//***********************************************************
// DCOUNT  --  Direction Table Counter. Used to determine
//             the number of directions of movement for any
//             given piece.
//***********************************************************
uint8_t dcount[7] = {
    4,4,8,4,4,8,8       // black pawn, white pawn, N, B, R, Q, K
};

//***********************************************************
// PVALUE  --  Point Value. Gives the point value of each
//             piece, or the worth of each piece.
//***********************************************************
uint8_t pvalue[6] = {
    1,3,3,5,9,10       // P, N, B, R, Q, K
};

//***********************************************************
// PIECES  --  The initial arrangement of the first rank of
//             pieces on the board. Use to set up the board
//             for the start of the game.
//***********************************************************
uint8_t pieces[8] = {
    4,2,3,5,6,3,2,4
};

//***********************************************************
// BOARD   --  Board Array.  Used to hold the current position
//             of the board during play. The board itself
//             looks like:
//             FFFFFFFFFFFFFFFFFFFF
//             FFFFFFFFFFFFFFFFFFFF
//             FF0402030506030204FF
//             FF0101010101010101FF
//             FF0000000000000000FF
//             FF0000000000000000FF
//             FF0000000000000060FF
//             FF0000000000000000FF
//             FF8181818181818181FF
//             FF8482838586838284FF
//             FFFFFFFFFFFFFFFFFFFF
//             FFFFFFFFFFFFFFFFFFFF
//             The values of FF form the border of the
//             board, and are used to indicate when a piece
//             moves off the board. The individual bits of
//             the other bytes in the board array are as
//             follows:
//             Bit 7 -- Color of the piece
//                     1 -- Black
//                     0 -- White
//             Bit 6 -- Not used
//             Bit 5 -- Not used
//             Bit 4 --Castle flag for Kings only
//             Bit 3 -- Piece has moved flag
//             Bits 2-0 Piece type
//                     1 -- Pawn
//                     2 -- Knight
//                     3 -- Bishop
//                     4 -- Rook
//                     5 -- Queen
//                     6 -- King
//                     7 -- Not used
//                     0 -- Empty Square
//***********************************************************
uint8_t BOARDA[120];

//***********************************************************
// ATKLIST -- Attack List. A two part array, the first
//            half for white and the second half for black.
//            It is used to hold the attackers of any given
//            square in the order of their value.
//
// WACT   --  White Attack Count. This is the first
//            byte of the array and tells how many pieces are
//            in the white portion of the attack list.
//
// BACT   --  Black Attack Count. This is the eighth byte of
//            the array and does the same for black.
//***********************************************************
uint8_t     wact[8];    // To fix ATKSAV_BUG2, 8 not 7
uint8_t     bact[8];

//***********************************************************
// PLIST   --  Pinned Piece Array. This is a two part array.
//             PLISTA contains the pinned piece position.
//             PLISTD contains the direction from the pinned
//             piece to the attacker.
//***********************************************************
uint8_t     PLISTA[10];     // pinned pieces, actual maximum
                            //  number is 8, alloc 10 for good
                            //  measure
uint8_t     plistd[10];     // corresponding directions

//***********************************************************
// POSK    --  Position of Kings. A two byte area, the first
//             byte of which hold the position of the white
//             king and the second holding the position of
//             the black king.
//
// POSQ    --  Position of Queens. Like POSK,but for queens.
//***********************************************************
uint8_t     POSK[2] = {
    SQ_e1,SQ_e8
};
uint8_t     POSQ[2] = {
    SQ_d1,SQ_d8
};

//***********************************************************
// SCORE   --  Score Array. Used during Alpha-Beta pruning to
//             hold the scores at each ply. It includes two
//             "dummy" entries for ply -1 and ply 0.
//             (Zargon - no -1 dummy entry)
//***********************************************************
#define MAX_DEPTH 20
#define ALLOCATION_PADDING 4
uint8_t SCORE[ MAX_DEPTH + ALLOCATION_PADDING ];

//***********************************************************
// PLYIX   --  Ply Table. Contains pairs of pointers, a pair
//             for each ply. The first pointer points to the
//             top of the list of possible moves at that ply.
//             The second pointer points to which move in the
//             list is the one currently being considered.
//***********************************************************

// Linked list head
ML_HEAD PLYIX[ MAX_DEPTH + ALLOCATION_PADDING ];

// Allocate next move here after returning to indexed ply
ML *    PLYIX_nxt[ MAX_DEPTH + ALLOCATION_PADDING ];

//***********************************************************
// 2) TABLE INDICES SECTION
//
// M1-M4   --  Working indices used to index into
//             the board array.
//
// T1-T3   --  Working indices used to index into Direction
//             Count, Direction Value, and Piece Value tables.
//
// INDX1   --  General working indices. Used for various
// INDX2       purposes.
//
// NPINS   --  Number of Pins. Count and pointer into the
//             pinned piece list.
//
// MLPTRI  --  Pointer into the ply table which tells
//             which pair of pointers are in current use.
//
// MLPTRJ  --  Pointer into the move list to the move that is
//             currently being processed.
//
// SCRIX   --  Score Index. Pointer to the score table for
//             the ply being examined.
//             (Not needed in Zargon because in C it is easy
//              to index into score table with NPLY instead)
//
// BESTM   --  Pointer into the move list for the move that
//             is currently considered the best by the
//             Alpha-Beta pruning process.
//
// MLLST   --  Pointer to the previous move placed in the move
//             list. Used during generation of the move list.
//             LST = last
//
// MLNXT   --  Pointer to the next available space in the move
//             list.
//             NXT = next
//
//***********************************************************
uint8_t  M1      =      0;
uint8_t  M2      =      0;
uint8_t  M3      =      0;
uint8_t  M4      =      0;
uint8_t  T1      =      0;
uint8_t  T2      =      0;
uint8_t  T3      =      0;
uint8_t  INDX1   =      0;
uint8_t  INDX2   =      0;
uint8_t  NPINS   =      0;
ML_HEAD *MLPTRI  =      PLYIX;
ML      *MLPTRJ  =      MLIST;
//uint8_t *SCRIX   =      0;
ML      *BESTM   =      0;
ML      *MLLST   =      0;
ML      *MLNXT   =      MLIST;

//
// 3) MISC VARIABLES
//

//***********************************************************
// VARIABLES SECTION
//
// KOLOR   --  Indicates computer's color. White is 0, and
//             Black is 80H.
//
// COLOR   --  Indicates color of the side with the move.
//
// P1-P3   --  Working area to hold the contents of the board
//             array for a given square.
//
// PMATE   --  The move number at which a checkmate is
//             discovered during look ahead.
//
// MOVENO  --  Current move number.
//
// PLYMAX  --  Maximum depth of search using Alpha-Beta
//             pruning.
//
// NPLY    --  Current ply number during Alpha-Beta
//             pruning.
//
// CKFLG   --  A non-zero value indicates the king is in check.
//
// MATEF   --  True if no legal moves. Sargon assumes mate
//             (sets flag to true) and only clears it when
//             a legal move is made. Original Sargon code
//             treated this as not_MATEF which was very
//             confusing - I've reversed every set/clear
//             and test operation to preserve original name
//             whilst keeping the same flow and making it
//             non confusing.
//
// VALM    --  The score of the current move being examined.
//
// BRDC    --  A measure of mobility equal to the total number
//             of squares white can move to minus the number
//             black can move to.
//
// PTSL    --  The maximum number of points which could be lost
//             through an exchange by the player not on the
//             move.
//
// PTSW1   --  The maximum number of points which could be won
//             through an exchange by the player not on the
//             move.
//
// PTSW2   --  The second highest number of points which could
//             be won through a different exchange by the player
//             not on the move.
//
// MTRL    --  A measure of the difference in material
//             currently on the board. It is the total value of
//             the white pieces minus the total value of the
//             black pieces.
//
// BC0     --  The value of board control(BRDC) at ply 0.
//
// MV0     --  The value of material(MTRL) at ply 0.
//
// PTSCK   --  A non-zero value indicates that the piece has
//             just moved itself into a losing exchange of
//             material.
//
// BMOVES  --  Our very tiny book of openings. Determines
//             the first move for the computer.
//
// Possible future names (just starting out :)
// KOLOR      bool is_sargon_black;     // Computer versus human or vice versa
// COLOR      bool is_black;            // Side to move

//***********************************************************
uint8_t KOLOR   =      0;
uint8_t COLOR   =      0;
uint8_t P1      =      0;
uint8_t P2      =      0;
uint8_t P3      =      0;
//uint8_t PMATE   =      0;
uint8_t MOVENO  =      0;
uint8_t PLYMAX  =      2;
uint8_t NPLY    =      0;
bool    CKFLG   =      false;
bool    MATEF   =      true;    // Mate unless proven otherwise
//uint8_t VALM    =      0;
uint8_t PTSL    =      0;
uint8_t PTSW1   =      0;
uint8_t PTSW2   =      0;
int8_t  MTRL    =      0;
int8_t  BRDC    =      0;
int8_t  BC0     =      0;
int8_t  MV0     =      0;
uint8_t PTSCK   =      0;
uint8_t BMOVES[12] = {
    SQ_e2,SQ_e4,0x10,        // e2-e4 double move
    SQ_d2,SQ_d4,0x10,        // d2-d4 double move
    SQ_e7,SQ_e5,0x10,        // e7-e5 double move
    SQ_d7,SQ_d5,0x10         // d7-d5 double move
};
//uint8_t LINECT = 0;
//char MVEMSG[5]; // = {'a','1','-','a','1'};

//
// 4) MOVE ARRAY
//

//***********************************************************
// MOVE LIST SECTION
//
// MLIST   --  A 2048 byte storage area for generated moves.
//             This area must be large enough to hold all
//             the moves for a single leg of the move tree.
//
// MLEND   --  The address of the last available location
//             in the move list.
//
// MLPTR   --  The Move List is a linked list of individual
//             moves each of which is 6 bytes in length. The
//             move list pointer(MLPTR) is the link field
//             within a move.
//
// MLFRP   --  The field in the move entry which gives the
//             board position from which the piece is moving.
//
// MLTOP   --  The field in the move entry which gives the
//             board position to which the piece is moving.
//
// MLFLG   --  A field in the move entry which contains flag
//             information. The meaning of each bit is as
//             follows:
//             Bit 7  --  The color of any captured piece
//                        0 -- White
//                        1 -- Black
//             Bit 6  --  Double move flag (set for castling and
//                        en passant pawn captures)
//             Bit 5  --  Pawn Promotion flag; set when pawn
//                        promotes.
//             Bit 4  --  When set, this flag indicates that
//                        this is the first move for the
//                        piece on the move.
//             Bit 3  --  This flag is set is there is a piece
//                        captured, and that piece has moved at
//                        least once.
//             Bits 2-0   Describe the captured piece.  A
//                        zero value indicates no capture.
//
// MLVAL   --  The field in the move entry which contains the
//             score assigned to the move.
//
//***********************************************************
#define ALLOC_GENEROUS_MOVES_PER_PLY_ALLOWANCE 160
#define ALLOC_MLIST_BASE (ALLOC_GENEROUS_MOVES_PER_PLY_ALLOWANCE * MAX_DEPTH)
#define ALLOC_MLIST_TAIL 400    // only slightly more than 200 moves per ply are even possible
ML      MLIST[ ALLOC_MLIST_BASE + ALLOC_MLIST_TAIL + ALLOCATION_PADDING ];

//**********************************************************
// PROGRAM CODE SECTION
//**********************************************************

//**********************************************************
// BOARD SETUP ROUTINE
//***********************************************************
// FUNCTION:   To initialize the board array, setting the
//             pieces in their initial positions for the
//             start of the game.
//
// CALLED BY:  DRIVER
//
// CALLS:      None
//
// ARGUMENTS:  None
//***********************************************************

void INITBD()
{
    // Pre-fill board with -1's
    memset( &BOARDA[0], -1, sizeof(BOARDA) );

    // Init the 64 squares within the 120 byte BOARD[] array
    uint8_t *dst = &BOARDA[SQ_a1];
    uint8_t *src = &pieces[0];
    for( int i=0; i<8; i++ )
    {
        *dst      = *src;               // White RNBQKBNR
        *(dst+10) = PAWN;
        *(dst+20) = 0;                  // empty squares
        *(dst+30) = 0;
        *(dst+40) = 0;
        *(dst+50) = 0;
        *(dst+60) = BPAWN;
        *(dst+70) = (BLACK | *src);     // Black RNBQKBNR
        src++;
        dst++;
    }

    //  Init King/Queen position list
    POSK[0] = SQ_e1;
    POSK[1] = SQ_e8;
    POSQ[0] = SQ_d1;
    POSQ[1] = SQ_d8;
}

//***********************************************************
// PATH ROUTINE
//***********************************************************
// FUNCTION:   To generate a single possible move for a given
//             piece along its current path of motion including:
//
//                Fetching the contents of the board at the new
//                position, and setting a flag describing the
//                contents:
//                          0  --  New position is empty
//                          1  --  Encountered a piece of the
//                                 opposite color
//                          2  --  Encountered a piece of the
//                                 same color
//                          3  --  New position is off the
//                                 board
//
// CALLED BY:  MPIECE
//             ATTACK
//             PINFND
//
// CALLS:      None
//
// ARGUMENTS:  Direction from the direction array giving the
//             constant to be added for the new position.
//***********************************************************

path_t PATH( int8_t dir )
{
    trace_func(FE_PATH);

    // Step along the path
    uint8_t piece = BOARDA[M2+=dir];

    // Off board?
    //  return 3 if off board
    if( piece == ((uint8_t)-1) )
        return PATH_OFF_BOARD;

    // Set P2=piece and T2=piece type (=piece&7)
    //  return 0 if empty
    else if(  0 == (T2 = (P2=piece)&7) )
        return PATH_EMPTY;

    // Else we have run into non zero piece P2
    //  return 1 if opposite color to origin piece P1
    //  return 2 if same color as origin piece P1
    return IS_SAME_COLOR(P2,P1) ? PATH_SAME_COLOR : PATH_OPPOSITE_COLOR;
}

//***********************************************************
// PIECE MOVER ROUTINE
//***********************************************************
// FUNCTION:   To generate all the possible legal moves for a
//             given piece.
//
// CALLED BY:  GENMOV
//
// CALLS:      PATH
//             ADMOVE
//             CASTLE
//             ENPSNT
//
// ARGUMENTS:  The piece to be moved.
//***********************************************************

void MPIECE( uint8_t piece )
{
    trace_func(FE_MPIECE);

    // Clear DOUBLE, PROMOTION and FIRST/CASTLED flag bits
    piece &= 0x87;
    bool empty = false;

    //  Decrement black pawns (so pawns, the only directional type, are 0 black and 1 white
    //   from now on in this function)
    if( piece == BPAWN )
        piece--;
    piece &= 7;      // clear colour flag to isolate piece type
    T1 = piece;

    // For minimax experiments, suppress king moves
    if( zargon_executable_documentation && piece==KING )
        return;

    /*

    How the piece moving tables work by example

    The tables:

        int8_t direct[24] = {   // idx: type of row
            +9,+11,-11,-9,      // 0:   diagonals
            +10,-10,+1,-1,      // 4:   ranks and files
            -21,-12,+8,+19,     // 8:   knight moves
            +21,+12,-8,-19,     // 12:  knight moves
            +10,+10,+11,+9,     // 16:  white pawn moves
            -10,-10,-11,-9      // 20:  black pawn moves
        };

        uint8_t dpoint[7] = {
            20,16,8,0,4,0,0     // black pawn->20, white pawn->16, knight->8,
                                //  bishop->0, rook->4, queen->0, king->0
        };

        uint8_t dcount[7] = {
            4,4,8,4,4,8,8       // knights, queens and kings 2 rows,
                                //  pawns, bishops and rooks 1 row
        };


    */

    // Loop through the direction vectors for the given piece
    //  eg Black pawn dir_idx   = 20,21,22,23
    //                dir_count =  4, 3, 2, 1
    //                move_dir  = -10, -10, -11, -9

    INDX2 = dpoint[T1];       //  Get direction pointer
    for( uint8_t dir_count = dcount[T1], dir_idx = INDX2;
         dir_count != 0;
         dir_count--, dir_idx++
       )
    {
        uint8_t move_dir = direct[dir_idx];

        // From position
        M2 = M1;

        // Loop through steps in each direction vector
        bool stepping = true;
        while( stepping )
        {
            stepping = false;   // further steps are actually exceptional
                                // (BISHOPS, ROOKS, QUEENS plus pawn double step)

            path_t path_result = PATH( move_dir );   //  Calculate next position
            // 0  --  New position is empty
            // 1  --  Encountered a piece of the
            //        opposite color
            // 2  --  Encountered a piece of the
            //        same color
            // 3  --  New position is off the
            //        board

            // Can move to empty squares or squares of the same color.
            if( path_result <= PATH_OPPOSITE_COLOR )
            {

                // Empty destination ?
                empty = (path_result==PATH_EMPTY);

                //  Is it a Piece?
                if( piece >= KNIGHT )
                {

                    //  Add move to list
                    ADMOVE();

                    // Keep stepping if not capture and it's a long range piece
                    if( empty && (piece==BISHOP || piece==ROOK || piece==QUEEN) )
                        stepping = true;
                }

                // It's a pawn, more complicated than pieces!
                else
                {

                    // For pawns, dir count 4 is single square
                    if( dir_count == 4 )
                    {

                        // Skip over dir_count==3 in the outer vector loop,
                        //  it's a special case that's handled in the inner
                        //  PATH() loop only. (See below *)
                        dir_idx++;
                        dir_count--;

                        // Is destination available?
                        if( empty)
                        {

                            // Check promotion
                            if( M2<=SQ_h1 || M2>=SQ_a8 )    // destination on 1st or 8th rank?
                                SET_PROMOTION(P2);            // set promotion flag

                            // Add single step move to move list
                            ADMOVE();

                            // Check Pawn moved flag, for double step
                            if( HAS_NOT_MOVED(P1) )
                            {

                                // This is the only pawn path that continues the inner PATH() stepping
                                //  loop (for just one more step - the possible double step)
                                stepping = true;
                            }
                        }
                    }

                    // For pawns, dir_count 3 indicates double step, but it's actually an
                    //  extension of the dir_count == 4 vector above rather than a vector
                    //  in it's own right, which is why we arrange to skip over it in the
                    //  outer vector loop. (See above *)
                    else if( dir_count == 3 )
                    {
                        // Is forward square empty ?
                        if( empty )
                            ADMOVE();
                    }

                    // For pawns, dir_count 1 and 2 are diagonal moves
                    else if( dir_count < 3 )
                    {
                        if( empty )
                            ENPSNT();               //  Try en passant capture
                        else
                        {
                            if( M2<=SQ_h1 || M2>=SQ_a8 )    // destination on 1st or 8th rank?
                                SET_PROMOTION(P2);            // set promotion flag
                            ADMOVE();                           // add to move list
                        }
                    }
                }
            }
        }
    }

    // Try Castling
    if( piece ==  KING )
        CASTLE();
 }

//***********************************************************
// EN PASSANT ROUTINE
//***********************************************************
// FUNCTION:   --  To test for en passant Pawn capture and
//                 to add it to the move list if it is
//                 legal.
//
// CALLED BY:  --  MPIECE
//
// CALLS:      --  ADMOVE
//                 ADJPTR
//
// ARGUMENTS:  --  None
//***********************************************************
void ENPSNT()
{
    trace_func(FE_ENPSNT);

    // Pawn position
    uint8_t idx = M1;

    // Add 10 for black
    if( IS_BLACK(P1) )
        idx += 10;

    // Check on en-passant capture rank
    if( idx<SQ_a5 || SQ_h5<idx )  // fifth rank a5-h5 ? So white captures black pawn
        return;  // not on fifth rank

    // Previous move must be first move for that piece
    if( !IS_FIRST_MOVE(MLPTRJ->flags) )
        return;

    // Get "to" position for previous move
    M4 = MLPTRJ->to;
    uint8_t piece = BOARDA[M4];
    P3 = piece;

    // Check that previous move was a pawn move
    piece &= 7;
    if( piece != PAWN )
        return;

    // Compare "to" position for previous and current moves
    int8_t diff = M4-M2;
    if( diff!=10 && diff!=-10) // should be one rank different
        return;

    // Set double move flag and add en-passant move in two steps
    SET_DOUBLE_MOVE(P2);
    ADMOVE();       // first step, move the pawn
    M3 = M1;    // save initial pawn position

    // Dummy pawn move, to effect capture, as second part of move
    M1 = M4;    // dummy pawn move "from"
    M2 = M4;    // dummy pawn move "to"
    P2 = P3;    // captured pawn
    ADMOVE();       // second step capture the pawn

    // Restore "from" position
    M1 = M3;
    ADJPTR();
}

//***********************************************************
// ADJUST MOVE LIST POINTER FOR DOUBLE MOVE
//***********************************************************
// FUNCTION:   --  To adjust move list pointer to link around
//                 second move in double move.
//
// CALLED BY:  --  ENPSNT
//                 CASTLE
//                 (This mini-routine is not really called,
//                 but is jumped to to save time.)
//
// CALLS:      --  None
//
// ARGUMENTS:  --  None
//***********************************************************
void ADJPTR()
{
    trace_func(FE_ADJPTR);

    // Adjust list pointer to point at previous move
    MLLST--;

    // Zero link
    MLLST->link_ptr = 0;
}

//***********************************************************
// CASTLE ROUTINE
//***********************************************************
// FUNCTION:   --  To determine whether castling is legal
//                 (Queen side, King side, or both) and add it
//                 to the move list if it is.
//
// CALLED BY:  --  MPIECE
//
// CALLS:      --  ATTACK
//                 ADMOVE
//                 ADJPTR
//
// ARGUMENTS:  --  None
//***********************************************************
void CASTLE()
{
    trace_func(FE_CASTLE);

    // If king has moved return
    if( HAS_MOVED(P1) )
        return;

    // If king is in check return
    if( CKFLG )
        return;

    // Check both sides, kingside first
    for( uint8_t i=0; i<2; i++ )
    {

        // King rook is king+3, Queen rook is king-4
        M3 = (uint8_t)(i==0 ? M1+3 : M1-4);

        // Check that it is an unmoved rook
        uint8_t piece = BOARDA[M3];
        piece &= 0x7f;
        if( piece == ROOK )
        {

            // Step from king rook left towards king, queen rook right towards king
            uint8_t step = (uint8_t)(i==0 ? (-1) : 1);

            // Save start rook position
            uint8_t starting_rook_pos = M3;

            // Step from the rook to the king, checking each square between
            for(;;)
            {

                // Use M3 as a rover, from rook to king
                M3 += step;
                piece = BOARDA[M3];

                // Must be empty (this will always stop loop when we reach the king)
                if( piece != 0 )
                    break;

                // Must not be under attack (except for b1 and b8)
                if( M3 != SQ_b1 && M3 != SQ_b8 && ATTACK() )
                    break;
            }

            // If we didn't stop *BEFORE* reaching king, we have found a legal
            //  castling move, represent it as a double move, king then rook
            if( M3 == M1 )
            {

                // M1 is king "from" position, M2 is the king "to" position
                M2 = M3;
                M2 -= step;
                M2 -= step;
                P2 = 0;
                SET_DOUBLE_MOVE(P2);    // set double move flag
                ADMOVE();       // add to list

                // M1 is rook "from" position, M2 is rook "to" position, one step from king
                M1 = starting_rook_pos;
                M2 = M3 - step;
                P2 = 0;       // clear move flags
                ADMOVE();       // add to list
                ADJPTR();       // re-adjust move list pointer

                // Restore King position
                M1 = M3;
            }
        }
    }
}

//***********************************************************
// ADMOVE ROUTINE
//***********************************************************
// FUNCTION:   --  To add a move to the move list
//
// CALLED BY:  --  MPIECE
//                 ENPSNT
//                 CASTLE
//
// CALLS:      --  None
//
// ARGUMENT:  --  None
//***********************************************************

void ADMOVE()
{
    trace_func_return_void(FE_ADMOVE);

    // Address of next location in move list
    ML *ml = MLNXT;

    // Original Sargon code checked for "out of memory" here, we
    //  now do it once in GENMOV() as an optimisation.
    //  Note that original Sargon code writes 0 to the *difference*
    //  of two pointers which makes no sense, then carries on. We
    //  panic and exit instead. But really we allocate far more space
    //  than will ever be needed

    // Address of previous move
    ML *previous_move = MLLST;

    // Save next as previous
    MLLST = ml;

    // Store as link address
    previous_move->link_ptr = ml;

    // If piece hasn't moved before set first move flag
    if( HAS_NOT_MOVED(P1) )
        SET_FIRST_MOVE(P2);

    // Now write move details
    ml->link_ptr = 0;           // store zero in link address
    ml->from  = M1;           // store "from" move position
    ml->to    = M2;           // store "to" move position
    ml->flags = P2;           // store move flags/capt. piece
    ml->val   = 0;              // store initial move value

    // Save next slot address
    MLNXT = ml + 1;
}

//***********************************************************
// GENERATE MOVE ROUTINE
//***********************************************************
// FUNCTION:  --  To generate the move set for all of the
//                pieces of a given color.
//
// CALLED BY: --  FNDMOV
//
// CALLS:     --  MPIECE
//                INCHK
//
// ARGUMENTS: --  None
//***********************************************************

void GENMOV()
{
    trace_func(FE_GENMOV);

    // Test for King in check
    bool inchk = INCHK(COLOR);
    CKFLG = inchk;

    // Next ply
    PLYIX_nxt[NPLY++] = MLNXT;    // save end of move list ptr
    MLPTRI = &PLYIX[NPLY];        // start of move linked list
    MLLST  = (ML *)MLPTRI;          // current end of list

    // Check that we haven't run out of memory
    //  (Zargon refinement - do it once per GENMOV() not every move in ADMOVE() )
    if( MLNXT > &MLIST[ALLOC_MLIST_BASE]  )
    {

        printf( "PANIC - Sargon out of memory\n" );
        fprintf( stderr, "PANIC - Sargon out of memory\n" );
        exit(0);
    }

    // Loop through the board
    for( uint8_t pos=SQ_a1; pos<=SQ_h8; pos++ )
    {
        M1 = pos;
        uint8_t piece = BOARDA[pos];

        // If border
        if( piece == 0xff )
        {
            pos++;
            continue;
        }

        // If piece not empty
        if( piece!=0 ) //&& piece!=0xff )
        {
            P1 = piece;

            // If piece color is side to move, gen moves
            if( IS_SAME_COLOR(COLOR,piece) )
            {

                // MPIECE() now uses piece including colour is P1
                //  rather than recreating it. Not sure why original
                //  code didn't do that
                MPIECE(P1);
            }
        }
    }
}

//***********************************************************
// CHECK ROUTINE
//***********************************************************
// FUNCTION:   --  To determine whether or not the
//                 King is in check.
//
// CALLED BY:  --  GENMOV
//                 FNDMOV
//                 EVAL
//
// CALLS:      --  ATTACK
//
// ARGUMENTS:  --  Color of king
//***********************************************************

bool INCHK( uint8_t color )
{

    // Set index M3 to point at White or Black king, Set P1 as piece
    //  with flags and T1 as piece type (piece&7)
	const uint8_t *p = &POSK[color?1:0];
	P1 = BOARDA[M3 = *p];
	T1 = P1 & 7;

    // Return true if there are attackers to the king
	return ATTACK();
}

//***********************************************************
// ATTACK ROUTINE
//***********************************************************
// FUNCTION:   --  To find all attackers on a given square
//                 by scanning outward from the square
//                 until a piece is found that attacks
//                 that square, or a piece is found that
//                 doesn't attack that square, or the edge
//                 of the board is reached.
//
//                 In determining which pieces attack
//                 a square, this routine also takes into
//                 account the ability of certain pieces to
//                 attack through another attacking piece. (For
//                 example a queen lined up behind a bishop
//                 of her same color along a diagonal.) The
//                 bishop is then said to be transparent to the
//                 queen, since both participate in the
//                 attack.
//
//                 In the case where this routine is called
//                 by CASTLE or INCHK, the routine is
//                 terminated as soon as an attacker of the
//                 opposite color is encountered.
//
// CALLED BY:  --  POINTS
//                 PINFND
//                 CASTLE
//                 INCHK
//
// CALLS:      --  PATH
//                 ATKSAV
//
// ARGUMENTS:  --  None
//***********************************************************

bool ATTACK()
{
    trace_func(FE_ATTACK);

    // Loop over the 16 directions in the direct[] table
    INDX2 = 0;
    const int8_t *dir_ptr = (int8_t *)direct;
    for( uint8_t dir_count=16; dir_count>0; dir_count-- )
    {
        int8_t dir = *dir_ptr++;
        uint8_t scan_count = 0;
        M2 = M3;

        // Stepping loop
        for(;;)
        {
            scan_count++;
            path_t path_result = PATH(dir);

            // PATH() return values
            // 0  --  New position is empty
            // 1  --  Encountered a piece of the opposite color
            // 2  --  Encountered a piece of the same color
            // 3  --  New position is off the board
            if( path_result==PATH_EMPTY && dir_count>=9 )
                continue; // empty square, not a knight, keep stepping
            if( path_result==PATH_EMPTY || path_result==PATH_OFF_BOARD )
                break;  // break to stop stepping

            // 1 -- Encountered a piece of the opposite color
            if( path_result == PATH_OPPOSITE_COLOR )
            {
                // Same color found already ?
                if( (scan_count&0x40) != 0 )
                    break;

                // Set opposite color found flag
                scan_count |= 0x20;
            }

            // 2 -- Encountered a piece of the same color
            else
            {
                // Opposite color found already?
                if( (scan_count&0x20) != 0 )
                    break;

                // Set same color found flag
                scan_count |= 0x40;
            }

            // Encountered a piece of either colour, determine if
            //  piece attacks square
            uint8_t piece = T2;

            // Knight moves?
            if( dir_count < 9 )
            {
                if( piece != KNIGHT )
                    break;
            }

            // Queen is good for ranks and diagonals
            else if( piece == QUEEN )
            {
                scan_count |= 0x80;
            }

            // King is good for ranks and diagonals for one step
            else if( (scan_count&0x0f) == 1 && piece == KING )
                ;

            // Ranks and files and rook?
            else if( dir_count < 13 )
            {
                if( piece != ROOK )
                    break;   // ranks and files and not rook
            }

            // Diagonals and bishop?
            else if( piece == BISHOP )
                ;

            // Diagonals and pawn
            else
            {

                // Count must be 1, pawn reach
                if( (scan_count&0x0f) != 1 || piece != PAWN )
                    break;

                // Pawn attack logic
                if( IS_WHITE(P2) )
                {
                    if( dir_count >= 15 )
                        break;   // not the right direction for this colour
                }
                else
                {
                    if( dir_count < 15 )
                        break;   // not the right direction for this colour
                }
            }

            // Get here if we've identified a suitable piece on the vector
            //
            // Check attacked piece type 1-6. Use 7 as a special sentinel
            //  value to indicate called from POINTS()
            if( T1 == 7 )
            {
                // If called from POINTS(), save attacker in attack list
                ATKSAV(scan_count,dir);
            }

            // Else if piece is opposite color, attacker found
            else if( (scan_count&0x20) != 0 )
            {
                return true;
            }

            // Keep stepping unless single step piece
            if( T2==KING || T2==KNIGHT )
                break;
        }
    }

    // No attackers
    return false;
}

//***********************************************************
// ATTACK SAVE ROUTINE
//***********************************************************
// FUNCTION:   --  To save an attacking piece value in the
//                 attack list, and to increment the attack
//                 count for that color piece.
//
//                 The pin piece list is checked for the
//                 attacking piece, and if found there, the
//                 piece is not included in the attack list.
//
// CALLED BY:  --  ATTACK
//
// CALLS:      --  PNCK
//
// ARGUMENTS:  --  None
//***********************************************************

void ATKSAV( uint8_t scan_count, int8_t dir )
{
    trace_func(FE_ATKSAV);

/*
    How this Works

    This routine collects an ordered list of up to 12 attackers (or
    defenders) of a square. The attackers (or defenders, but from
    now on I'll just say attackers even though it could also be
    defenders) are organised into 6 double entry slots, one for
    each piece type. The slots are byte sized at PAWN, KNIGHT,
    BISHOP, ROOK, QUEEN, KING (1,2,3,4,5,6 repectively) offset from
    the start of the wact or bact 7 byte array, leaving offset 0
    for the attacker count in a 7 byte data structure. Two entries
    are packed into one slot by using the two nibbles of a byte.
    The values stored are 1,3,3,5,9,10 respectively for each
    piece type, i.e. the conventional pawn value of the pieces
    with 10 used for the king. Under normal circumstances up to
    two pieces of each type are present, sufficient for all but
    edge cases as only two pawns can ever combine attacks on
    one square and Sargon doesn't really do underpromotion. A
    zero value is used to indicate an unused entry in the table.
    Basically the attacking values are placed into position in
    a sparse matrix so that ordered values are available without
    needing any sorting.

    Some examples;

    5,0x01,0x00,0x03,0x05,0x09,0x0a -> PBRQK

    A square is attacked by a pawn, a bishop, a rook, a queen and
    a king. This is also the order, it's setup this way because
    in chess you usually prefer to capture with your lowest value
    piece first when you have a choice. Sargon was written way
    before master level computer chess was possible and it was
    happy to get it right more often than not, without worrying
    about unusual edge cases.

    5,0x01,0x33,0x00,0x05,0x09a -> PNNRQ

    Both entries of the knight slot are used, indicating two
    capturing knights.

    3,0x00,0x00,0x03,0x00,0x59,0x00 -> BQR

    A bishop, queen and rook in that order. The ATKSAV algorithm
    and data structure is set up to accommodate the situation
    where you cannot capture in the preferred lowest value piece
    first order because you have either rooks or bishops lined
    up behind a queen. Here a rook is behind the queen. The
    least significant nibble is ordered ahead of the most
    significant nibble, so 0x59 not 0x95. In fact 0x95 never
    occurs because a rook and queen only share one slot in the
    table in this specific situation where the rook is behind
    the queen so the queen must come first.

    4,0x00,0x00,0x03,0x00,0x59,0x05 -> BQRR

    What if two rooks are lined up behind a queen? (two bishops
    are a little implausible, especially in the no
    underpromotion world of Sargon). In that case one of the
    rooks slides over into the king's slot.

    5,0x00,0x00,0x03,0x00,0x59,0xa5 -> BQRRK

    Finally, a situation where the king also attacks the square,
    no problem there is rook and queen in the queen slot and
    another rook and the king in the king's slot. The king's
    slot may have 0xa5 indicating rook followed by king but
    never 0x5a indicating king followed by rook, similar to
    (although the other way around) to the way the queen's
    slot may have 0x59 but never 0x95.

    These complications are handled with some surprisingly
    compact code - translated directly from the Sargon 1978
    original which made good use of special Z80 nibble
    opcodes. See comments below. However, the code is not
    set up to deal with promotion, I suspect the trade-off
    was maximise speed and efficiency for all but extreme
    edge cases, similar to the ROYALT() situation (one king
    plus one queen) which is fine, but we can make a very
    worthwhile improvement by allocating one extra byte
    (so 8 bytes total not 7) to avoid a very unfortunate
    buffer overflow in the following situation

    5,0x00,0x00,0x00,0x00,0x99,0x55,0x0a

    Here two queens and two rooks fully occupy the king and
    queen slots, before a king is added. In that case the
    king is the piece that triggers the p++ overflow in the
    code below, and an extra byte beyond the king slot
    should be added to accommodate this. I will tag this
    with ATKSAV_BUG2, for search purposes. Note that this
    is an edge of an edge case, if the king is encountered
    first it will be shifted out of the king slot by a
    second rook and lost, a different and less serious problem
    (in general ATKSAV() doesn't necessarily fully cope with
    promotion edge cases, ATKSAV_BUG2 is judged special and
    worthy of a fix simply because it involves buffer
    overflow)

 */

    // If there are pins, check whether this attacking piece is
    //  pinned and therefore not worthy of being saved to the list
    if( NPINS )
    {
        bool invalid_attacker = PNCK(NPINS,dir);
        if( invalid_attacker )
            return;
        // scan_count = dir;   // reproduce bug in original Sargon
        // ATKSAV_BUG is "fixed" (more accurately, absent) by simply omitting or commenting out "scan_count = dir" here
    }

    // Point at White or Black attack list
    uint8_t *p = IS_BLACK(P2) ? bact : wact;

    // First byte of attack list is count, increment it
    (*p)++;

    // Rest of list is 6 slots, one for each piece type
    uint8_t offset = P2 & 0x07;   // get piece type

    // If queen previously found on this vector use Queen slot as shown
    //  in the rook (or bishop, or queen actually) behind queen examples
    //  in "How this works" above
    if( (scan_count&0x80) != 0 )   // Queen found this scan ?
        offset = QUEEN;
    p += offset;    // point at piece type slot

    // Add the value of the piece as a nibble to attack list
    uint8_t piece_value = pvalue[T2-1];     // 1,3,3,5,9 or 10 for king
    uint8_t hi = *p&0xf0;
    uint8_t lo = *p&0x0f;
    if( lo!=0 && hi==0 )
    {

        // Add second attacker into high nibble
        *p = (piece_value<<4) + lo;

        // In the tricky rooks or bishops behind queen
        // scenario, the Queen must already be in the
        // queen slot, so it will correctly always be
        // in the low nibble (ordered first) position,
        // so 0x59 not 0x95 as discussed above

        // If we add a king into the king slot, after
        // another piece has overflowed into the king
        // slot, this clause will correctly add the
        // king into the high nibble, leaving the
        // overflow piece as the low nibble (ordered
        // first, the king should always be ordered
        // last). So 0xa5 instead of the incorrect
        // 0x5a as discussed above.
    }
    else
    {

        // If lo != 0 then hi cannot be 0 either [because
        //  we didn't take if( lo!=0 && hi==0 ) above]
        if( lo != 0 )   // if both nibbles occupied  
            p++;        //     use the next slot

        // Add new attacker into low nibble while shifting
        //  possible existing attacker into high nibble
        *p = (*p<<4) + piece_value;

        // In the tricky rooks or bishops behind queen
        // scenario, the Queen must already be in the
        // queen slot, so if we take this else{} block
        // then lo != 0 (because queen in queen slot)
        // which implies in turn that p++; above has
        // happened, overflowing us into the king slot.
        // If the king value (0x0a) is already present
        // it will correctly be shifted into the high
        // nibble, so that it is ordered last, so 0xa5
        // instead of the incorrect 0x5a as discussed
        // above.

        // ATKSAV_BUG2 occurs if both entries of the
        // king slot are used by overflows from the
        // queen slot and then the king tries to use
        // the king slot, a p++ overflow into an 8th
        // byte in the buffer occurs, which is a
        // problem if we only allocated 7 bytes as
        // in Sargon 1978. Note that this bug is an
        // extreme edge case, eg two rooks need to be
        // lined up behind two queens, nothing like
        // ATKSAV_BUG in terms of overall
        // significance
    }
}

//***********************************************************
// PIN CHECK ROUTINE
//***********************************************************
// FUNCTION:   --  Checks to see if the attacker is in the
//                 pinned piece list. If so he is not a valid
//                 attacker unless the direction in which he
//                 attacks is the same as the direction along
//                 which he is pinned. If the piece is
//                 found to be invalid as an attacker, the
//                 return to the calling routine is aborted
//                 and this routine returns directly to ATTACK.
//
// CALLED BY:  --  ATKSAV
//
// CALLS:      --  None
//
// ARGUMENTS:  --  The direction of the attack. The
//                 pinned piece count.
//***********************************************************

// Returns true if attacker is not a valid attacker
bool PNCK( uint16_t pin_count, int8_t attack_direction )
{
    trace_func(FE_PNCK);

    // Loop over the pin list
    bool not_first_find=false;
    uint8_t *p = &PLISTA[0];  // Pin list address
    bool expired = false;
    while(!expired)
    {

        // Search list for position of piece (Z80_CPIR)
        bool found = false;
        while( !found )
        {
            found = (M2 == *p);
            p++;
            pin_count--;
            if( pin_count == 0 )
                break;
        }
        expired = (pin_count==0);

        //  If not found, then the attacker is not pinned and invalid
        if( !found )
            return false;

        // If it's not the first find, then the attacker is pinned
        if( not_first_find )
            return true;
        not_first_find = true;

        // Check whether pin direction is same as attacking direction
        int8_t dir = *(int8_t *)(p+9);
        if( dir != attack_direction && (0-dir) != attack_direction  )
        {

            // If it's the first find, and pin direction is not
            //  the attack direction, then the attacker is pinned
            //  and invalid
            return true;
        }
    }

    // If expired (end of list), then the attacker is not pinned
    return false;
}

//***********************************************************
// PIN FIND ROUTINE
//***********************************************************
// FUNCTION:   --  To produce a list of all pieces pinned
//                 against the King or Queen, for both white
//                 and black.
//
// CALLED BY:  --  FNDMOV
//                 EVAL
//
// CALLS:      --  PATH
//                 ATTACK
//
// ARGUMENTS:  --  None
//***********************************************************

void PINFND()
{
    trace_func(FE_PINFND);
    NPINS = 0;

    // Loop over 4 royal pieces
    for( uint8_t i=0; i<4; i++ )
    {
        uint8_t *p = i<2 ? &POSK[i] : &POSQ[i-2];

        // Check piece is on the board
        if( *p == 0 )
            continue;

        // Loop over all directions
        M3 = *p;              //  Save position as board index
        P1 = BOARDA[M3];
        INDX2 = 0;
        int8_t *y = &direct[INDX2];
        for( uint8_t dir_count=8; dir_count>0; dir_count-- )
        {
            int8_t dir = *y++;      // get direction of scan
            M2 = M3;                // get King/Queen position
            M4 = 0;                 // clear pinned piece saved pos

            // Step through squares in this direction
            bool stepping = true;
            while( stepping )
            {
                stepping = false;
                path_t path_result = PATH(dir);  // next position

                // If empty, carry on stepping
                if( path_result == PATH_EMPTY )
                {
                    stepping = true;
                }

                // Piece of same color it might be a pinned piece
                else if( path_result==PATH_SAME_COLOR && M4==0 )
                {

                    // Register a possible pin position
                    M4 = M2;
                    stepping= true;  // keep stepping
                }

                // Else piece of different colour and we have a potential pinned piece
                else if( path_result==PATH_OPPOSITE_COLOR && M4 != 0 )
                {
                    bool save_pinned_piece = false;

                    // Bishop pins piece to king or queen ?
                    if( dir_count >=5 && T2 == BISHOP )
                    {
                        save_pinned_piece = true;
                    }

                    // Rook pins piece to king or queen ?
                    else if( dir_count <5 && T2 == ROOK )
                    {
                        save_pinned_piece = true;
                    }

                    // Queen pins piece to king or queen ?
                    else if( T2 == QUEEN )
                    {

                        // If king, yes that's a pin
                        if( (P1&7) == KING )
                            save_pinned_piece = true;
                        else
                        {

                            // If queen do an attackers v defenders calculation
                            T1 = 7;
                            memset( wact, 0, sizeof(wact) );
                            memset( bact, 0, sizeof(bact) );
                            ATTACK();
                            int8_t defenders_minus_attackers;
                            int8_t *wact = (int8_t *)this->wact;
                            int8_t *bact = (int8_t *)this->bact;
                            if( IS_BLACK(P1) )   // Is queen black ?
                            {
                                defenders_minus_attackers = *bact - *wact;
                            }
                            else
                            {
                                defenders_minus_attackers = *wact - *bact;
                            }
                            if( defenders_minus_attackers < 1 )
                                save_pinned_piece = true;
                        }
                    }

                    // Save direction of pin and position of pinned piece
                    if( save_pinned_piece )
                    {
                        plistd[NPINS]   = dir;
                        PLISTA[NPINS++] = M4;
                    }
                }
            }
        }
    }
}

//***********************************************************
// EXCHANGE ROUTINE
//***********************************************************
// FUNCTION:   --  To determine the exchange value of a
//                 piece on a given square by examining all
//                 attackers and defenders of that piece.
//
// CALLED BY:  --  POINTS
//
// CALLS:      --  NEXTAD
//
// Parameters: Piece value of current square in half pawns
// Returns:    Trading profit in half pawns if piece is captured 
//***********************************************************
int8_t XCHNG( int8_t piece_val )
{
    trace_func(FE_XCHNG);

/*
    How this Works

    We are calculating the profit or (loss) of capturing the
    piece on the current square by a series of exchanges.
    The material units are half pawns, so pawn=2, knight=6
    etc.

    It doesn't matter which side is to move. (So the capture
    might not be possible until next move). During the
    capturing sequence, the color of capturing and defending
    pieces swaps. In terms of points accumulation, we add
    the value of captured pieces of the same color as the
    original piece on the square (and subtract the value
    of captured attackers of the opposite color to the
    original piece on the square).

    Main algorithm is;
    Loop until run out of defenders or attackers
      Add value of initial captured piece and defenders to points
      Subtract value of captured attackers from points

    Some examples, note the '@' symbols, which are explained below.

    Rook attacks a rook, net points +10
        Step  Attacker   Attacked  Defender  Points
        1     Rook(10)   Rook(10)  -         +10

    Bishop attacks a rook defended by a pawn, net points 4
        Step  Attacker   Attacked  Defender  Points
        1     Bishop(6)  Rook(10)  Pawn(2)   +10
        2     Pawn(2)    Bishop(6) -         -6

    Rook attacks a rook defended by a pawn, net points 0
        Step  Attacker   Attacked  Defender  Points
        1     Rook(10)   Rook(10)  Pawn(2)   +10
        2     Pawn(2)    Rook(10)  -         -10

    Knight and bishop attack a rook defended by knight and bishop, net points +4
        Step  Attacker   Attacked  Defender  Points
        1     Knight(6)  Rook(10)  Knight(6) +10
        2     Knight(6)  Knight(6) Bishop(6) -6
        3     Bishop(6)  Knight(6) Bishop(6) +6
        4     Bishop(6)  Bishop(6) -         -6

    Queen ahead of rook attacks rook defended by rook, net points +2
        Step  Attacker   Attacked  Defender  Points
    @   1     Queen(18)  Rook(10)  Rook(10)  +10
        2     Rook(10)   Queen(18) Rook(10)  -18
        3     Rook(10)   Rook(10)   -        +10

    Knight and bishop attack a pawn defended by knight, net points +2
        Step  Attacker   Attacked  Defender  Points
    @   1     Knight(6)  Pawn(2)   Knight(6) +2
        2     Knight(6)  Knight(6) Bishop(6) -6
        3     Bishop(6)  Knight(6) -         +6

    Knight and bishop attack a pawn defended by knight and bishop, net points -4
        Step  Attacker   Attacked  Defender  Points
    @   1     Knight(6)  Pawn(2)   Knight(6) +2
        2     Knight(6)  Knight(6) Bishop(6) -6
        3     Bishop(6)  Knight(6) Bishop(6) +6
        4     Bishop(6)  Bishop(6) -         -6

    Knight and bishop attack a pawn defended by rook and king, net points 0
        Step  Attacker   Attacked  Defender  Points
    @   1     Knight(6)  Pawn(2)   Rook(10)  +2
        2     Rook(10)   Knight(6) Bishop(6) -6
        3     Bishop(6)  Rook(10)  King(20)  +10
        4     King(20)   Bishop(6) -         -6

    Two rooks ahead of a queen attack a rook defended by rook and king, net points 20
        Step  Attacker   Attacked  Defender  Points
        1     Rook(10)   Rook(10)  Rook(10)  +10
        2     Rook(10)   Rook(10)  Rook(10)  -10
        3     Rook(10)   Rook(10)  King(20)  +10
    @   4     King(20)   Rook(10)  Queen(18) -10
        5     Queen(18)  King(20)  -         +20

    A queen ahead of two rooks attacks a rook defended by rook and king, net points 12
        Step  Attacker   Attacked  Defender  Points
    @   1     Queen(18)  Rook(10)  Rook(10)  +10
        2     Rook(10)   Queen(18) Rook(10)  -18
        3     Rook(10)   Rook(10)  King(20)  +10
        4     King(20)   Rook(10)  Rook(18)  -10
        5     Rook(18)   King(20)  -         +20

    The algorithm works reasonably well, however let's introduce an
    improvement. The @ symbols show points where we refine things by
    switching to a different algorithm as follows;

    If have attacker > attacked and there is a defender
        Don't proceed with remaining net points loop, end now and
        this attacked value might be applied to net points (or not).
        To determine whether this attacked value is applied (YES) or
        not (NO);
        Secondary loop
            If defender value < attacker value end and NO
            Get next attacker, if absent end and NO
            Get next defender, if absent end and YES

    Note that in this secondary loop, we get a new attacker and defender in
    every iteration, rather than swapping sides with defenders becoming
    attackers.

    The logic of this is that a valuable attacker attacking a low value
    defended piece can normally be dismissed as not viable immediately.
    But if a series of defenders that are just as valuable as their
    corresponding attackers are eventually outnumbered by attackers
    that is an exception and we judge the initial capture as viable,
    although the sequence of exchanges (trades) is likely to end with
    the initial capture by the valuable attacker.

    Applying this refinment to the earlier examples gives improved
    results I think we can agree;

    Queen ahead of rook attacks rook defended by rook, net points 0
        Step  Attacker   Attacked  Defender  Points
    @   1     Queen(18)  Rook(10)  Rook(10)  +10 NO (defender < attacker)

    Knight and bishop attack a pawn defended by knight, net points +2
        Step  Attacker   Attacked  Defender  Points
    @   1     Knight(6)  Pawn(2)   Knight(6) +2 YES (defender absent at step 2)
        2     Bishop(6)            -            

    Knight and bishop attack a pawn defended by knight and bishop, net points 0
        Step  Attacker   Attacked  Defender  Points
    @   1     Knight(6)  Pawn(2)   Knight(6) +2 NO (attacker absent at step 3)
        2     Bishop(6)            Bishop(6)    
        3     -                                  

    Knight and bishop attack a pawn defended by rook and king, net points 0
        Step  Attacker   Attacked  Defender  Points
    @   1     Knight(6)  Pawn(2)   Rook(10)  +2 NO (attacker absent at step 3)
        2     Bishop(6)            King(20)             
        3     -                                  

    Two rooks ahead of a queen attack a rook defended by rook and king, net points 10
        Step  Attacker   Attacked  Defender  Points
        1     Rook(10)   Rook(10)  Rook(10)  +10
        2     Rook(10)   Rook(10)  Rook(10)  -10
        3     Rook(10)   Rook(10)  King(20)  +10
    @   4     King(20)   Rook(10)  Queen(18) -10 NO (defender < attacker)

    A queen ahead of two rooks attacks a rook defended by rook and king, net points 0
        Step  Attacker   Attacked  Defender  Points
    @   1     Queen(18)  Rook(10)  Rook(10)  +10 NO (defender < attacker)

*/

    bool black = IS_BLACK(P1);
    bool have_reversed_sides = false;

    uint8_t *wact = this->wact;
    uint8_t *bact = this->bact;

    uint8_t count_white = *wact;
    uint8_t count_black = *bact;

    // Value in half pawns of first piece in exchange sequence
    int8_t attacked_val = piece_val;

    // Retrieve first attacker
    int8_t attacker_val = black ? NEXTAD( count_white, wact )
                                : NEXTAD( count_black, bact );

    // Return if none
    if( attacker_val == 0 )
        return 0;

    // Initialise points won or lost
    int8_t points = 0;

    // Loop through attackers and defenders
    // Main algorithm is;
    // Loop until run out of defenders or attackers
    //   Add value of initial captured piece and its defenders to points
    //   Subtract value of captured attackers from points
    //   Alternate sides, defender becomes attacker at next iteration
    for(;;)
    {

        // Get next defender
        int8_t defender_val = black ? NEXTAD( count_black, bact )
                                    : NEXTAD( count_white, wact );

        // If have a defender and attacker > attacked
        //     Don't proceed with remaining net points loop, end now and
        //     this attacked value might be applied to net points (or not).
        //     To determine whether this attacked value is applied (YES) or
        //     not (NO);
        //     Secondary loop
        //         If defender value < attacker value end and NO
        //         Get next attacker, if absent end and NO
        //         Get next defender, if absent end and YES
        bool attacker_gt_attacked = (attacker_val>attacked_val);
        while( defender_val!=0 && attacker_gt_attacked )
        {

            // Defender less than attacker ?
            if( defender_val < attacker_val )
                return points; // yes - return

            // Get next attacker
            attacker_val = black ? NEXTAD( count_white, wact )
                                 : NEXTAD( count_black, bact );
            if( attacker_val == 0 )
                return points; // return if none

            //  Get next defender
            defender_val = black ? NEXTAD( count_black, bact )
                                 : NEXTAD( count_white, wact );
            // if defender_val == 0, fall through to add or subtract 
            //  attacked_val to points then end
        }

        // Add values of captured defenders, subtract values
        //  of captured attackers (in the context of the
        //  starting position)
        if( have_reversed_sides )
            points -= attacked_val;
        else
            points += attacked_val;

        // Return at end of list
        if( defender_val == 0 )
            return points; 

        // Prev attacker becomes defender
        attacked_val = attacker_val;
        have_reversed_sides = !have_reversed_sides;
        black = !black;
    }
    return points;
}

//***********************************************************
// NEXT ATTACKER/DEFENDER ROUTINE
//***********************************************************
// FUNCTION:   --  To retrieve the next attacker or defender
//                 piece value from the attack list, and delete
//                 that piece from the list.
//
// CALLED BY:  --  XCHNG
//
// CALLS:      --  None
//
// ARGUMENTS:  --  Attack list addresses.
//                 Side flag
//                 Attack list counts
//
// Parameters:     Remaining count, current nibble pointer
//                 (both passed by reference and updated)
// Returns:        Value in half pawns
//***********************************************************

uint8_t NEXTAD( uint8_t& count, uint8_t* &p )
{
    trace_func(FE_NEXTAD);
    uint8_t val = 0;

    // Not at end of list ?
    if( count != 0 )
    {

        // Decrement list count
        count--;

        // Find next piece slot
        do
        {
            p++;               // increment list pointer
        } while( *p == 0 );    // keep going if empty

        // Get nibble value from list and remove it
        val = *p & 0x0f;    // order is low nibble first
        *p = *p >> 4;

        // Double it
        val = val+val;
        p--;    // decrement list pointer to retrieve second
                // (high) nibble (if present) next
    }
    return val;
}

//***********************************************************
// POINT EVALUATION ROUTINE
//***********************************************************
//FUNCTION:   --  To perform a static board evaluation and
//                derive a score for a given board position
//
// CALLED BY:  --  FNDMOV
//                 EVAL
//
// CALLS:      --  ATTACK
//                 XCHNG
//                 LIMIT
//
// ARGUMENTS:  --  None
//
// Returns: Points score, convention is "smaller is better for
//          the side that just moved" 1 is best score, 255 is
//          worst score, 128 is neutral.
//***********************************************************

uint8_t POINTS()
{
    trace_func_return_uint8_t(FE_POINTS);

/*
    How this Works

    As mentioned elsewhere, the basic score (or points)
    calculation is

    points = 4*LIMIT(29,net_material_gain) + LIMIT(6,net_board_control_gain)

    Where units of material are half pawns and units of
    board control are squares attacked.

    The LIMIT() constraints restrict the score dynamic
    range so that 8 bit variables can be used.

    net_material_gain is the change in net_material since
    the ply 0 base position.

    net_board_control_gain is the change in net_board_control
    since the ply 0 base position.

    In both cases the word 'net' means the difference between
    sides, we use the convention that the difference is relative
    to COLOR which when POINTS() runs reflects the COLOR of the
    side that just moved (meaning that we score the position
    according to the side that created the position, which makes
    sense because fundamentally we are looking for the best
    move for that side).

    To represent values with only 8 bits, we use gain of net
    value from the base position, so a difference of
    differences if you like.

    The net material gain and net board control gain are
    calculated via the variables MTRL (and MV0) and BRDC (and
    BC0). These variables are adjusted slightly from their raw
    values, as follows.
    
    Board control is adjusted by bonuses and penalties as
    follows;

    - Unmoved bishop or knight, 2 point penalty.
    - Castling, 6 point bonus.
    - King has not castled but has moved, 2 point penalty.
    - Rook or Queen moves before move 7, 2 point penalty.
    - Moving a piece to an enprise location, sets board control to zero.

    Material is adjusted based on en-prise pieces of either
    color. Every piece is judged en-prise (or not) by routine
    XCHNG().

    XCHNG() makes its best attempt to do a deep en-prise evaluation,
    without search, by ordering attackers and defenders and judging
    whether the piece can be safely (profitably) taken. It judges
    a piece en-prise if a positive trading profit is available, eg
    if a rook can be captured at the expense of a minor piece, then
    the rook is en-prise and the available profit will be 4 (so 5-3
    = 2 pawns, units are half pawns). 

    The first material adjustment based on the XCHNG() calculation
    is reduction of half a pawn in the value of any piece of
    either color that is en-prise. The piece is judged unstable I
    suppose.

    With those adjustments complete we are nearly ready to apply;

    points = 4*LIMIT(29,net_material_gain) + LIMIT(6,net_board_control_gain)

    but before then there are some additional adjustments (that are
    not reflected in MTRL, MV0, BRDC and BC0 variables).
    
    Most importantly there are points lost and points won material
    adjustments, these names are relative to the side that moved
    to create the current position. So points lost refers to pieces
    that can be taken by the other side, that is the side that moves
    next. The points lost adjustment is the largest trading profit
    available to the other side (as judged by XCHNG(), minus the
    half pawn adjustment that the lost piece has already
    accumulated in the basic net material calculation.

    The points won adjustment is more conservative, since these
    points represent a threat rather than points that can be
    cashed in immediately. The side that just moved has to wait
    for the opponent to move before they can move again and win
    the points.

    The points won adjustment is the second greatest trading
    profit available to the side that just moved, minus the
    half point adjustment, divided by two. The adjustment is
    zero unless at least two pieces are en-prise. The logic
    of this is that the opponent has a move to defend or
    move one vulnerable piece, but may not be able to cope
    with two attacks. The division by two reflects the
    uncertainty inherant in applying this reasoning without
    search.

    Finally POINTS() checks whether the last move played moved
    a piece to an enprise location (again as judged by XCHNG()).
    This is considered likely to be a serious error and so
    additional penalty adjustments are made as follows;

    - Any points won adjustment is cancelled (set to zero)
    - net_board_control_gain is set to zero (not necessarily
    a penalty to the side that just moved actually) - presumably
    the idea is to avoid a subtle board control issue overturning
    a likely tactical blunder.

    Finally 128 is added to shift from a signed range to an
    unsigned range, as discussed at length elsewhere.

    Detailed example POINTS() calculations are presented in the
    'Working examples of POINTS() calculation' section below.

*/

    int8_t *wact = (int8_t *)this->wact;
    int8_t *bact = (int8_t *)this->bact;

    // Init points algorithm variables
    MTRL  = 0;
    BRDC  = 0;
    PTSL  = 0;
    PTSW1 = 0;
    PTSW2 = 0;
    PTSCK = 0;

    // Attacked piece type 1-6 for pawn to king. Use 7 as a special sentinel
    //  value to indicate to ATTACK() it's being called by POINTS()
    T1 = 7;

    // Loop around board
    for( M3=SQ_a1; M3<=SQ_h8; M3++ )
    {
        uint8_t piece = BOARDA[M3];

        //  Off board edge ?
        if( piece == 0xff )
        {
            M3++;
            continue;
        }

        // Piece with flags
        P1 = piece;

        // Piece without flags
        piece &= 7;
        T3 = piece;

        // Pawn (or empty) ?
        if( piece < KNIGHT )
            ;

        // Bishop or knight
        else if( piece < ROOK )
        {

            // If bishop or knight has not moved, 2 point penalty
            if( HAS_NOT_MOVED(P1) )
            {
                int8_t bonus = -2;
                if( IS_BLACK(P1) )
                    bonus = 2;  // 2 point penalty for Black
                BRDC += bonus;
            }
        }

        // King
        else if( piece == KING )
        {

            // 6 point bonus for castling
            if( IS_CASTLED(P1) )
            {
                int8_t bonus = +6;
                if( IS_BLACK(P1) )
                    bonus = -6;     // 6 point bonus for Black
                BRDC += bonus;
            }

            // Else if king has not castled but has moved, 2 point penalty
            else if( HAS_MOVED(P1) )
            {
                int8_t bonus = -2;
                if( IS_BLACK(P1) )
                    bonus = 2;  // 2 point penalty for Black
                BRDC += bonus;
            }
        }

        // Rook or queen early in game
        else if( MOVENO < 7 )
        {

            // If rook or queen early in the game HAS moved, 2 point penalty
            if( HAS_MOVED(P1) )
            {
                int8_t bonus = -2;
                if( IS_BLACK(P1) )
                    bonus = 2;  // 2 point penalty for Black
                BRDC += bonus;
            }
        }

        // Zero out attack lists
        memset( wact, 0, sizeof(wact) );
        memset( bact, 0, sizeof(bact) );

        // Build attack list for square
        ATTACK();

        // Get (White attacker count - Black attacker count) and accumulate
        //  into board control score
        BRDC += (*wact-*bact);

        // If square is empty continue loop
        if( P1 == 0 )   // get piece on current square
            continue;

        // Check for an en-prise piece on this square, for either color.
        //  XCHNG() makes its best attempt to do a deep en-prise evaluation,
        //  without search, by ordering attackers and defenders and judging
        //  whether the piece can be safely (profitably) taken. It sets
        //  points to a positive profit if that is available, eg if a rook
        //  can be captured at the expense of a minor piece, then points
        //  will be 4 (so 5-3 = 2 pawns, units are half pawns).
        int8_t attacked_piece_val = (int8_t) (2*pvalue[T3-1]); // units of value are half pawns
        int8_t points = XCHNG( attacked_piece_val );

        // If piece is nominally lost
        if( points > 0 )
        {

            //  Devalue an unstable piece by half a Pawn value in MTRL calculation
            attacked_piece_val--;

            // COLOR is still set to the side that just moved. If color of piece
            //  under attack matches color of side that just moved, then it can
            //  be taken next move, we set "points lost" by the side that just moved
            //  to (almost) the full value of this loss, almost as much of a negative
            //  as if the material had already been lost
            if( IS_SAME_COLOR(COLOR,P1) )
            {

                // Save the worst such loss
                if( points >= PTSL )
                {
                    PTSL = points;

                    // Is the lost piece the one moving ?
                    if( M3 == MLPTRJ->to )
                    {

                        // Yes, save position as a flag, in the final
                        //  points tally we will adjust the points to
                        //  punish / discourage moving a piece to an
                        //  en-prise location
                        PTSCK = M3; 
                    }
                }
            }

            // Else color of piece under attack doesn't match color of the side that
            //  just moved. In this case the side that just moved is now attacking
            //  an en-prise piece. We call such material "points won" by analogy to the
            //  previously discussed "points lost", but since this material is not won
            //  immediately the positive effect is much less than the full material
            //  loss of points lost, this attack is merely a future possiblility of
            //  winning material. The method chosen by Sargon to discount points won is
            //  to only count a positive contribution if two separate pieces are
            //  en-prise to attacks by the side just moved, (eg a fork), and to count
            //  half the least valued of the two pieces.
            else
            {

                // Points won
                int8_t temp = points;

                // PTSW1 is set to the largest points won value
                if( points >= PTSW1 )
                {

                    // Update max points won (but save previous value)
                    temp = PTSW1;
                    PTSW1 = points;
                }

                // PTSW2 is set to the second largest points won value
                if( temp >= PTSW2 )
                {
                    PTSW2 = temp;
                }
            }
        }

        // Accumulate total material
        if( IS_BLACK(P1) )
            attacked_piece_val = 0-attacked_piece_val;    // negate piece value if Black
        MTRL += attacked_piece_val;
    }

    // Punish moving a piece into an en-prise location firstly by devaluing
    //  points won (even more)
    if( PTSCK != 0 )
    {
        PTSW1 = 0;
    }

    // Adjust points lost to reflect the half pawn reduction in material already
    //  accumulated into MTRL
    int8_t ptsl = PTSL;
    if( ptsl != 0 )
        ptsl--;

    // As discussed earlier points won is far less tangible than points lost, it's
    //  just a hope for the future. Calculate its actual value as half of the lesser
    //  valued of the two most valuble en-prise attacks, if and only if there are
    //  at least two such attacks, and and only after discounting a half pawn's
    //  value as we did for points lost.
    int8_t ptsw = (PTSW1!=0 && PTSW2!=0) ? (PTSW2-1)/2 : 0;

    // Points won net = points won - points lost
    ptsw -= ptsl;

    // Harmonise conventions:
    //  Material and board control are bigger is better for White
    //  Points won net are bigger is better for the side that just moved
    //  Harmonise on "bigger is better for White" for now
    if( IS_BLACK(COLOR) )
        ptsw = 0-ptsw;  // so negate points won net if Black just moved

    // Add net material on board
    ptsw += MTRL;

    // Subtract material at ply 0
    ptsw -= MV0;

    // Limit to +/- 30 (Sargon refinement => 29 see asterisked comments
    //  below about higher weighting for mates in fewer moves)
    int8_t points = LIMIT(29,ptsw);

    // Board control points minus board control at ply zero
    int8_t bcp = BRDC - BC0;

    // Punish moving a piece into an en-prise location a second time by
    //  setting board control points to zero
    if( PTSCK != 0 )
        bcp = 0;

    // Limit to +/- 6
    bcp = LIMIT(6,bcp);

    // Add material*4
    points = points*4 + bcp;

    // Change convention from "bigger is better for White"
    //  to "smaller is better for the side that just moved"
    // If White just moved negate a score that was bigger better for White
    // If Black just moved a score that was bigger better for White is already smaller is
    //  better for Black
    if( IS_WHITE(COLOR) )
        points = 0-points;

    // Rescale score (neutral = 0x80)
    // Convention is still "smaller is better for the side that just moved"
    //  but scale is different;
    //   before: -127 is smallest value, +127 is largest, 0 is neutral
    //   after:  1 is smallest value, 255 is largest, 128 is neutral
    // As discussed in "How Sargon Works" this has two benefits, Z80
    // assembly does unsigned comparisons more easily than signed comparisons
    // and 0 becomes available as a magic or sentinel value.
    points += 0x80;
    return (uint8_t)points;
}

//***********************************************************
// LIMIT ROUTINE
//***********************************************************
// FUNCTION:   --  To limit the magnitude of a given value
//                 to another given value.
//
// CALLED BY:  --  POINTS
//
// CALLS:      --  None
//
// ARGUMENTS:  --  Input  - Limit and value to be limited
//                 Output - Limited value
//***********************************************************

int8_t LIMIT( int8_t limit, int8_t val )
{

    // Negative values, eg limit=6, val=-7 => -6
    if( val < 0 )
    {
        limit = 0-limit;    // make limit negative too
        if( val < limit )   // if val is more negative than limit
            val = limit;
    }

    // Positive values, eg limit=6, val=7 => 6
    else
    {
        if( val > limit )
            val = limit;
    }
    return val;
}

//***********************************************************
// MOVE ROUTINE
//***********************************************************
// FUNCTION:   --  To execute a move from the move list on the
//                 board array.
//
// CALLED BY:  --  CPTRMV
//                 PLYRMV
//                 EVAL
//                 FNDMOV
//                 VALMOV
//
// CALLS:      --  None
//
// ARGUMENTS:  --  None
//***********************************************************

void MOVE()
{
    trace_func(FE_MOVE);

    //  Load move list pointer
    ML *p = MLPTRJ;

    // Loop for possible double move
    for(;;)
    {

        // "From" position
        M1 = p->from;

        // "To" position
        M2 = p->to;

        // Get captured piece plus flags
        uint8_t captured_piece_plus_flags = p->flags;

        // Get piece moved from "from" pos board index
        uint8_t piece = BOARDA[M1];

        // Promote pawn if required
        if( IS_PROMOTION(captured_piece_plus_flags) )
        {
            piece |= 4; // change pawn to a queen 0x01->0x05 or 0x81->0x85
        }

        // Update queen position if required
        else if( (piece&7) == QUEEN )
        {
            uint8_t *q = &POSQ[0];    // addr of saved queen position
            if( IS_BLACK(piece) )       // is queen black ?
                q++;                    // increment to black queen pos
            *q = M2;                  // set new queen position
        }

        // Update king position if required
        else if( (piece&7) == KING )
        {
            uint8_t *q = &POSK[0];    // addr of saved king position
            if( IS_DOUBLE_MOVE(captured_piece_plus_flags) )  // castling ?
                SET_CASTLED(piece);
            if( IS_BLACK(piece) )       // is king black ?
                q++;                    // increment to black king pos
            *q = M2;                  // set new king position
        }

        // Set piece moved flag
        SET_MOVED(piece);

        // Insert piece at new position
        BOARDA[M2] = piece;

        // Empty previous position
        BOARDA[M1] = 0;

        // Double move ?
        if( IS_DOUBLE_MOVE(captured_piece_plus_flags) )
        {
            p = MLPTRJ;  // reload move list pointer
            p++;           // go to second move of double move
        }
        else
        {

            // Was captured piece a queen ?
            if( (captured_piece_plus_flags & 7) == QUEEN )
            {

                // Clear queen royalty position after capture
                uint8_t *q = &POSQ[0];
                if( IS_BLACK(captured_piece_plus_flags) )  // is queen black ?
                    q++; // increment to black queen pos
                *q = 0;
            }
            return;
        }
    }
}

//***********************************************************
// UN-MOVE ROUTINE
//***********************************************************
// FUNCTION:   --  To reverse the process of the move routine,
//                 thereby restoring the board array to its
//                 previous position.
//
// CALLED BY:  --  VALMOV
//                 EVAL
//                 FNDMOV
//                 ASCEND
//
// CALLS:      --  None
//
// ARGUMENTS:  --  None
//***********************************************************

void UNMOVE()
{
    trace_func(FE_UNMOVE);

    //  Load move list pointer
    ML *p = MLPTRJ;

    // Loop for possible double move
    for(;;)
    {

        // "From" position
        M1 = p->from;

        // "To" position
        M2 = p->to;

        // Get captured piece plus flags
        uint8_t captured_piece_plus_flags = p->flags;

        // Get piece moved from "to" pos board index
        uint8_t piece = BOARDA[M2];

        // Unpromote pawn if required
        if( IS_PROMOTION(captured_piece_plus_flags) )
        {
            piece &= 0xfb; // change queen to a pawn 0x05->0x01 or 0x85->0x81
        }

        // Update queen position if required
        else if( (piece&7) == QUEEN )
        {
            uint8_t *q = &POSQ[0];    // addr of saved queen position
            if( IS_BLACK(piece) )       // is queen black ?
                q++;                    // increment to black queen pos
            *q = M1;                  // set previous queen position
        }

        // Update king position if required
        else if( (piece&7) == KING )
        {
            uint8_t *q = &POSK[0];    // addr of saved king position
            if( IS_DOUBLE_MOVE(captured_piece_plus_flags) )  // castling ?
                CLR_CASTLED(piece);     // clear castled flag
            if( IS_BLACK(piece) )       // is king black ?
                q++;                    // increment to black king pos
            *q = M1;                  // set previous king position
        }

        // If this is the first move for piece, clear piece moved flag
        if( IS_FIRST_MOVE(captured_piece_plus_flags) )
        {
            CLR_MOVED(piece);
        }

        // Return piece to previous board position
        BOARDA[M1] = piece;

        // Restore captured piece with cleared flags
        uint8_t temp = captured_piece_plus_flags & 0x8f;
        BOARDA[M2] = temp;

        // Double move ?
        if( IS_DOUBLE_MOVE(captured_piece_plus_flags) )
        {
            p = MLPTRJ;  // reload move list pointer
            p++;           // go to second move of double move
        }
        else
        {

            // Was captured piece a queen ?
            if( (captured_piece_plus_flags & 7) == QUEEN )
            {

                // Restore queen royalty position after capture
                uint8_t *q = &POSQ[0];
                if( IS_BLACK(captured_piece_plus_flags) )  // is queen black ?
                    q++; // increment to black queen pos
                *q = M2;
            }
            return;
        }
    }
}

//***********************************************************
// SORT ROUTINE
//***********************************************************
// FUNCTION:   --  To sort the move list in order of
//                 increasing move value scores.
//
// CALLED BY:  --  FNDMOV
//
// CALLS:      --  EVAL
//
// ARGUMENTS:  --  None
//***********************************************************
bool compare_points(const ML& p1, const ML& p2) { return p1.val < p2.val; }

void SORTM()
{
    trace_func(FE_SORTM);

/*
    How this Works

    The sort technique is merge sort. The list of moves stays in the
    original order (unlike the C++ sort above), and the sort property
    is obtained by threading a linked list through the stationary moves.
    The list is divided conceptually into two sections, a sorted section
    followed by an unsorted section. Initially the sorted section is
    zero sized. We loop through the list of moves scoring them one by
    one with EVAL() and immediately merging the newly scored move into
    the sorted section increasing its length by one and simultaneously
    decreasing the length of the unsorted section by one.
    The first merge is trivial ('merging' an element into an empty list
    is just an append operation). Subsequent merges involve stepping
    through the sorted portion of the list to find the right place to
    link the move in to extend the sorted chain by one.

    Loop over the unsorted list starting at the ply pointer MLPTRI. The
    link_ptr can be used by both the unsorted and sorted lists because
    a move is on one list or the other, never both.
    This means that as soon as the unsorted rover advances it can lose
    its connection to the ply pointer MLPTRI, and sorted moves are in
    fact linked into a new sorted list reusing MLPTRI as the head pointer
    
    If the list is originally say;
     KDJHKAFHKF
    
    We divide it into two with a sorted/unsorted partition; Initially
     |KDJHKAFHKF   nbr sorted = 0
    
    After 'sorting' one element
     K|DJHKAFHKF   nbr sorted = 1
    
    After sorting two elements
     DK|JHKAFHKF   nbr sorted = 2
    
    After sorting three elements
     DJK|HKAFHKF   nbr sorted = 3
    
    After sorting all elements
     ADFFHHJKKK|   nbr sorted = 10
    

    Example used in line line by line comments below
    After sorting three elements
     DJK|HKAFHKF   nbr sorted = 3
    (|KDJHKAFHKF   original list)
    
     u = unsorted list (pointers are straight line left to right)
     s = MLPTRI sorted list (pointers hop about)  
     +---+
     | s |   u
     | | |   |
     V V |   V
     K D J | H-> K-> A-> F-> H-> K-> F   nbr sorted = 3
       | ^
       | |
       +-+

*/

    // Alternative implementation of SORTM() using the standard C++
    //  library to do the sorting. It works, but it's actually a little
    //  slower than the standard Sargon merge sort below.
    #if 0

    // Input to SORTM() is a list of adjacent MLs (moves) pointed to by
    //  the ply pointer MLPTRI and ending with the last move MLLST. The
    //  moves are unscored, so start by looping through them and scoring
    //  them with EVAL() whilst also establishing conventional begin and
    //  end ptrs (by convention end points one beyond the last element)
    ML *ml_begin = MLPTRI->link_ptr;
    ML *ml = ml_begin;
    while( ml <= MLLST )
    {   
        MLPTRJ = ml;
        ml->val = EVAL();
        if( IS_DOUBLE_MOVE(ml->flags) )
        {
            uint8_t val = ml->val;
            ml++;
            ml->val = val;  // put the move val into the second half of the move
                            // so it has the same value as the first half, and
                            // use std::stable_sort() not std::sort() so the
                            // tied first and second half will retain their
                            // order relative to each other and other possibly
                            // tied moves
        }
        ml++;
    }
    ML *ml_end = ml;

    // Now sort them in place
    std::stable_sort( ml_begin, ml_end, compare_points );

    // Now link the sorted moves into a linked list
    for( ml=ml_begin; ml && ml<ml_end; ml = ml->link_ptr )
    {
        ML *ml_next = ml+1;
        if( IS_DOUBLE_MOVE(ml->flags) )
        {
            ml_next->val = 0;
            ml_next++;
        }
        if( ml_next >= ml_end )
            ml->link_ptr = NULL;
        else
            ml->link_ptr = ml_next;
    }

    // Leave MLPTRJ pointing at the best move and MLLST pointing at the
    //  worst move, just to match the Sargon SORTM() behaviour
    MLPTRJ           = ml_begin;
    MLLST            = ml_end-1;

    #else
    // The original Sargon implementation is by necessity more complicated,
    //  given the lack of a standard Z80 sort facility!
    ML *sorted_tail = 0;   // sorted tail needs to be relinked into
                           // sorted list after each sort step
    ML_HEAD *unsorted_rover = MLPTRI;

    // Loop over the unsorted list, EVAL() and sort one move at a time
    // Example from above, we are just finishing up sorting J and then
    //  we are going to do H
    for(;;)
    {
        // Next unsorted element
        // Example: (unsorted_rover = J)->H->K->A->F->H->K->F
        // Example: unsorted_move = H
        ML *unsorted_move = unsorted_rover->link_ptr; 

        // Extend sorted list with the sorted tail
        // Example: the previous time round J was promoted at the
        //  expense of K
        //  So MLPTRI->D->K changed to MLPTRI->D->J and K was unlinked
        //  So link K after J, so now MLPTRI->D->J->K is the sorted list
        //  See also the *asterisked example comment at the bottom of
        //  the loop
        unsorted_rover->link_ptr = sorted_tail;
                                        
        // Return if end of list
        if( unsorted_move == 0 )
        {
            return;
        }

        // Evaluate this unsorted move
        // Example: unsorted_move = H
        MLPTRJ = unsorted_move;               
        MLPTRJ->val = EVAL();

        // Search loop, find the right point in the sorted list
        ML_HEAD *sorted_rover = MLPTRI;  // sorted moves replace unsorted moves in ply list MLPTRI

        // Example: MLPTRI -> D -> J -> K   
        for(;;)
        {

            // Get next move from sorted list
            // Example iteration 1: D
            // Example iteration 2: J
            sorted_tail = sorted_rover->link_ptr;

            // End of list ?
            // Example iteration 1: D == null? (NO)
            // Example iteration 2: J == null? (NO)
            if( sorted_tail == 0 )
            {
                break;
            }

            // Compare value to list value (note VALM = MLPTRJ->val)
            // Example iteration 1: H < D? (NO)
            // Example iteration 2: H < J? (YES)
            if( MLPTRJ->val < sorted_tail->val )   // is unsorted better than sorted?
            {
                break;  // Yes sorted_rover->link_ptr will point to the new unsorted
                        // element instead of the inferior old sorted element
            }

            // Continue search through sorted loop
            sorted_rover = (ML_HEAD *)sorted_tail;
        }

        // Link new move into list
        // Example before: MLPTRI -> D->J->K 
        // Example now   : MLPTRI -> D->H   (J->K the sorted_tail is unlinked)
        // J->K has been unlinked, it will be linked to H at the *top of the loop
        //  but only after the next unsorted move is retrieved from H's current
        //  link ptr
        sorted_rover->link_ptr = unsorted_move;

        // Continue unsorted loop
        unsorted_rover = (ML_HEAD *)unsorted_move;
    }
    #endif
}

//***********************************************************
// EVALUATION ROUTINE
//***********************************************************
// FUNCTION:   --  To evaluate a given move in the move list.
//                 It first makes the move on the board, then if
//                 the move is legal, it evaluates it, and then
//                 restores the board position.
//
// CALLED BY:  --  SORT
//
// CALLS:      --  MOVE
//                 INCHK
//                 PINFND
//                 POINTS
//                 UNMOVE
//
// ARGUMENTS:  --  None
//
// Returns: Score as calculated by POINTS() or zero for illegal
//          move
//***********************************************************

uint8_t EVAL()
{
    trace_func(FE_EVAL);
    uint8_t points = 0;

    // Make move on the board array
    MOVE();

    // Determine if move is legal
    bool inchk = INCHK(COLOR);

    // Score of zero for illegal move
    if( inchk )
        points = 0;
    else
    {

        // Compile pinned list
        PINFND();

        // Assign points to move
        points = POINTS();
        callback_after_points(points);
    }

    // Restore board array
    UNMOVE();
    return points;
}

//***********************************************************
// FIND MOVE ROUTINE
//***********************************************************
// FUNCTION:   --  To determine the computer's best move by
//                 performing a depth first tree search using
//                 the techniques of alpha-beta pruning.
//
// CALLED BY:  --  CPTRMV
//
// CALLS:      --  PINFND
//                 POINTS
//                 GENMOV
//                 SORTM
//                 ASCEND
//                 UNMOVE
//
// ARGUMENTS:  --  None
//***********************************************************

void FNDMOV()
{
    trace_func(FE_FNDMOV);

 /*
    How this Works

    FNDMOV() is the heart of Sargon, it calculates the best move it can find,
    using minimax as the basic algorithm, optimised with alpha-beta for better
    performance. Refer to 'How Sargon Works' at the bottom of this file to
    understand the background to the discussion here.
    
    From that documentation here is an outline of FNDMOV() in pseudo code;

    Set NPLY = 1 and generate move ply 1 list
    If not at max ply, score and sort the moves
    Loop through the current move list
         If no more moves in move list
            If NPLY == 1 return
            Get SCORE (a) from score ply table and Ascend (NPLY--, undo move)
         Else if more moves in move list
            Make the move
            If not yet at max depth
                Generate moves at next ply and Descend (NPLY++)
                If not at max ply, score and sort the moves
                Continue loop to iterate through the new move list
            Else if max depth
                Evaluate SCORE (b) at leaf node using POINTS()
                Unmake the move
        SCORE available, from (a [bubble up]) or (b [leaf])
        If score is better or equal to score above in the score ply table
            Alpha Beta cutoff, Ascend (NPLY--, undo move). This abandons
             the current move list, this reply has refuted the current
             move a ply higher. That move will not be the best move at
             that ply, we prefer a previously analysed alternative and
             its final score. There is no need to analyse the other
             replies in the current move list.
        Else if score is better than score in current score ply table
            Update score ply table
            If NPLY == 1
                 Update best move found to date, if it gives mate return
    End loop

    There is some additional logic handled within the same loops to detect
    and score mate (and stalemate), so here is a slightly more elaborate
    version;

    Set NPLY = 1 and generate move ply 1 list
    Set MATE = true ;mate unless we prove otherwise
    If not at max ply, score and sort the moves
    Loop through the current move list
         If no more moves in move list
            If NPLY == 1 return
            If MATE still set
                SCORE (a) is MATE or STALEMATE based on whether we were in check
            Else
                Get SCORE, also (a) from score ply table
            Ascend (NPLY--, undo move)
         Else if more moves in move list
            Make the move
            If not yet at max depth
                Skip the move if it was scored as illegal
                Generate moves at next ply and Descend (NPLY++)
                Set MATE = true ;mate unless we prove otherwise
                If not at max ply, score and sort the moves
                Continue loop to iterate through the new move list
            Else if max depth
                The move hasn't been scored, so check it's legal (doesn't put us in check)
                If the move puts the other side in check do an extra ply
                    Generate moves at next ply and Descend (NPLY++)
                    Set MATE = true ;mate unless we prove otherwise
                    Continue loop to iterate through the new move list
                Evaluate SCORE (b) at leaf node using POINTS()
                Set MATE = false;  ;Do this for every legal move that's SCORE()ed here
                Unmake the move
        SCORE available, from (a [bubble up]) or (b [leaf])
        If score is better or equal to score above in the score ply table
            Alpha Beta cutoff, Ascend (NPLY--, undo move). This abandons
             the current move list, this reply has refuted the current
             move a ply higher. That move will not be the best move at
             that ply, we prefer a previously analysed alternative and
             its final score. There is no need to analyse the other
             replies in the current move list.
        Else if score is better than score in current score ply table
            Update score ply table
            If NPLY == 1
                 Update best move found to date, if it gives mate return
    End loop

 */

    // Book move ?
    if( MOVENO == 1 )
    {
        BOOK();
        return;
    }

    //  Initialize best move
    NPLY  = 0;
    BESTM = 0;

    //  Initialize ply list pointers
    MLNXT  = MLIST;
    MLPTRI = PLYIX;
    
    // The original Sargon code actually sets it this way which is
    //  a tricky way of saving one element in the PLYIX array
    //MLPTRI = &PLYIX[-1];    // don't worry, it's incremented just before first ptr store

    // Initialise color
    COLOR = KOLOR;      // Set side to move is Sargon

    // Initialize score table
    memset( SCORE, 0, sizeof(SCORE) );

    // Init board control and material
    BC0 = 0;
    MV0 = 0;

    //  Compile pin list
    PINFND();

    //  Evaluate board at ply 0
    TOGGLE(COLOR);    // POINTS() expects COLOR to be side just moved, not side to move
    uint8_t points = POINTS();
    callback_after_points(points);
    TOGGLE(COLOR);    // Restore COLOR
    BC0 = BRDC;     // Strictly speaking we didn't need to toggle color, and Sargon Z80
    MV0 = MTRL;     //  doesn't bother, because the calculation of both BRDC and MTRL
                        //  in POINTS() does not depend on COLOR

    // Generate move list for ply 1, from start position
    MATEF = true;             // Assume mate unless legal move found
    GENMOV();                   // Generate list of moves
    if( PLYMAX > NPLY )
        SORTM();                // If not at max ply, score and sort (for alpha-beta) the moves
    MLPTRJ = (ML *)MLPTRI;  // Current move is first move in the move list for this ply

    // Loop through the moves
    for(;;)
    {
        bool is_leaf_node = false;

        //  If more moves in move list
        if( MLPTRJ->link_ptr != 0 )
        {

            MLPTRJ           = MLPTRJ->link_ptr;    // next move in move list
            MLPTRI->link_ptr = MLPTRJ;              // update ply pointer to point current move

            // Not yet at max depth, make the move
            if( NPLY < PLYMAX )
            {

                // If score is zero (illegal move) continue looping
                if( MLPTRJ->val == 0 )
                    continue;

                // Execute move on board array
                MOVE();
            }

            // Else max depth
            else
            {

                //  Execute move on board array
                MOVE();

                // Check move legality
                bool inchk = INCHK(COLOR); // illegal if we are in check after making move

                //  If move not legal, restore board position and continue looping
                if( inchk )
                {
                    UNMOVE();
                    continue;
                }

                // At max depth we normally make the leaf POINTS() calculation that's
                //  subsequently backed up to non-leaf nodes by minimax (plus alpha-beta)
                // But
                //  If move gives check, go one ply deeper to check for mate
                // So
                //  leaf node if move does not check or if we have already gone one move
                //  deeper
                if( NPLY > PLYMAX || !INCHK(COLOR^0x80) )
                {
                    is_leaf_node = true;
                }
            }

            // If not leaf node generate a move list for this node
            if( !is_leaf_node )
            {

                // Toggle color
                TOGGLE(COLOR);

                // If new colour is white increment move number
                if( IS_WHITE(COLOR) )
                    MOVENO++;

                // Update score
                SCORE[NPLY+1] = SCORE[NPLY-1];
                tracef( "Descending, initialise ply %d score with ply %d score %s\n", NPLY+1, NPLY-1, score_txt(SCORE[NPLY-1]).c_str() );

                // Generate moves at next ply
                MATEF = true;                 // assume mate unless legal move found
                GENMOV();                       // generate list of moves

                // While we are descending we sort moves into best to worst order
                // using the scoring function (SORTM() calls the scoring function
                // POINTS()) and immediately continue descending. The sort is only
                // performed to speed up the algorithm by making alpha-beta cutoffs
                // more likely. No need to sort at max depth (there's not going to
                // be alpha-beta cutoffs at the leaves)
                if( PLYMAX > NPLY )
                    SORTM();                    // not at max ply, so call sort
                MLPTRJ = (ML *)MLPTRI;      // set current move to first move in
                                                //  the move list for this ply

                // Continue loop to iterate through the new move list
                continue;   
            }
        }

        // Get to this point if
        //  if( MLPTRJ->link_ptr == 0 )   // No more moves in move list
        //  OR if a leaf node
        // Apply minimax and alpha beta and then ASCEND() up tree

        // Score the node
        uint8_t score_smaller_is_better = 0;
        uint8_t score_bigger_is_better  = 0;

        // Is it a leaf node
        if( is_leaf_node )
        {
            // Compile pin list
            PINFND();

            // Evaluate move
            uint8_t points = POINTS();
            callback_after_points(points);
            MLPTRJ->val = points;
            //VALM = points;

            // Restore board position
            UNMOVE();
            score_smaller_is_better = points;             // get value of move
            tracef( "Leaf node, score_smaller_is_better=%s\n", score_txt(score_smaller_is_better).c_str() );
            MATEF = false;            // it's not mate
        }

        // Else if legal move found, so not mate or stalemate, ASCEND
        else if( !MATEF )
        {
            if( NPLY == 1 )           // at top of tree ?
                return;                 // yes
            ASCEND();                   // ascend one ply in tree

            // Get backed up score (score of the best reply) from
            //  the ply one down we just ascended from. Note that
            //  scores in the ply table are bigger_is_better but
            //  bigger_is_better for replies is smaller_is_better
            //  for the move the replies are replying to
            score_smaller_is_better = SCORE[NPLY+1];
        }

        // Else if mate or stalemate
        else
        {
            score_smaller_is_better = 128;  // Stalemate score
                                            // Note that Sargon is not robust in the
                                            // presence of stalemate - it's evaluated
                                            // as net gain = neutral rather than
                                            // absolute score = neutral.
            if( CKFLG )   // test check flag
            {
                score_smaller_is_better = 0xff;   // if in check, then checkmate score
                                         //  (player to move has worse possible score)

                // Sargon refinement* - weight mates higher if they take
                //  less moves. Mate in 1 is 0xff remains the highest
                //  score. Reduce this value by up to 4. The 4 score
                //  slots opened up are obtained by changing the basic
                //  score formula
                //  from
                //    4*LIMIT(30,material) + LIMIT(6,board control)
                //    (maxes out at 126)
                //  to
                //    4*LIMIT(29,material) + LIMIT(6,board control)
                //    (maxes out at 122)
                uint8_t reduce = (NPLY-2)/2;
                if( reduce > 4 )
                    reduce = 4;
                score_smaller_is_better -= reduce;
                // Further notes;
                // Sargon mates on the move is detected at NPLY=2, reduce=0
                // Sargon mates in 2 is detected at NPLY=4, reduce=1
                // Sargon mates in 3 is detected at NPLY=6, reduce=2
                // Sargon mates in 4 is detected at NPLY=8, reduce=3
                // Sargon mates in 5 (or more) is detected at NPLY=10 (or more), reduce=4
                // Sargon mated next move is detected at NPLY=3, reduce=0
                // Sargon mated in 2 is detected at NPLY=5, reduce=1 etc
                tracef( "Mate detected, NPLY=%d, reduce=%d\n", NPLY, reduce );
            }
            MATEF = false;     // mate flag has served its purpose
        }

        // Alpha Beta cutoff ?
        // How to think about Alpha Beta:
        // Minimax is minimising or maximising to determine the best move
        // in a generated list. Maybe the generated list is the replies
        // to the move D where D is itself in the higher level list
        // A,B,C,D... Minimax will be trying each reply to D to see which
        // is best.
        // Alpha Beta instead checks whether we can optimise by abandoning
        //  this list of replies because a reply refutes move D.
        //  "Wait a minute, this reply already means that move D is no good,
        //   because it proves the opponent can do better against D than
        //   against the best to date (B say). So stop wasting time on D"

        // Score table scores are flipped, so bigger is better
        const uint8_t *table_bigger_is_better = &SCORE[NPLY-1];
        //tracef( "Alpha-beta cutoff if score_smaller_is_better<=ply above: %s (score_smaller_is_better=%u, ply above=%u)\n",
        //        score_smaller_is_better<=*table_bigger_is_better?"YES":"NO", score_smaller_is_better, *table_bigger_is_better );
        trace_alpha_beta( score_smaller_is_better, *table_bigger_is_better );
        if( zargon_executable_documentation )
            callback_test_alpha_beta_cutoff( score_smaller_is_better, table_bigger_is_better );

        // If this reply to D (for example) is better (or equal) than the best score
        //  so far for A,B and C then D is refuted. To see the best score so far
        //  for A,B and C we look into the table one ply higher. But table
        //  scores have the convention bigger_is_better aren't they incompatible
        //  with smaller_is_better scores? No because table scores are
        //  bigger_is_better for alternating colours, so a score that's
        //  smaller_is_better for White at this ply, can be compared to a score
        //  that's bigger_is_better for Black at the adjacent ply (since bigger
        //  is better for Black means smaller is better for White).
        //  See the explanation and worked example in "How Sargon Works?" for more
        //  discussion.
        if( score_smaller_is_better <= *table_bigger_is_better )  // compare to score above
        {

            // Alpha-beta cutoff
            ASCEND();  // ascend one ply in tree, abandoning these replies
            continue;
        }

        // Flip score (twos complement)
        score_bigger_is_better = (score_smaller_is_better^0xff)+1;
        tracef( "is the best move if score_bigger_is_better > ply score: %s (score_smaller_is_better=%s, score_bigger_is_better=%s, ply score=%s)\n",
                      (score_bigger_is_better > SCORE[NPLY])?"YES":"NO",
                      score_txt( (score_bigger_is_better^0xff)+1 ).c_str(),
                      score_txt( score_bigger_is_better ).c_str(),
                      score_txt( SCORE[NPLY] ).c_str() );

        // Is this the best reply to date?
        bool score_greater = (SCORE[NPLY] < score_bigger_is_better);
        if( zargon_executable_documentation )
            callback_is_this_best_move( score_bigger_is_better, &SCORE[NPLY] );
        if( !score_greater )
            continue;   // continue unless score is greater

        // Save bigger_is_better score in table
        SCORE[NPLY] = score_bigger_is_better;
        //tracef( "SCORE updated, score_bigger_is_better=%u\n", score_bigger_is_better );
        trace_score_updated( score_bigger_is_better );
        callback_yes_best_move();

        // At top of tree ?
        if( NPLY != 1 )
            continue;   // no - loop

        // Set best move pointer = current move pointer
        BESTM = MLPTRJ;

        //  Was it mate on the move ?
        if( SCORE[1] != 0xff )
            continue;   // no - loop

        // Subtract 2 from maximum ply number
        //  (Presumably so Sargon will find the mate faster when it is
        //   its turn to play next - but this is not really necessary
        //   or desirable in Sargon x86 / C++ ports so commented out)
        // PLYMAX -= 2;
        return;
    }
}

//***********************************************************
// ASCEND TREE ROUTINE
//***********************************************************
// FUNCTION:  --  To adjust all necessary parameters to
//                ascend one ply in the tree.
//
// CALLED BY: --  FNDMOV
//
// CALLS:     --  UNMOVE
//
// ARGUMENTS: --  None
//***********************************************************

void ASCEND()
{
    trace_func(FE_ASCEND);
    tracef( "ASCEND()\n" );

    // Toggle color
    TOGGLE(COLOR);

    // If new colour is Black, decrement move number
    if( IS_BLACK(COLOR) )
        MOVENO--;

    // Decrement ply counter and update pointers
    NPLY--;
    MLNXT  = PLYIX_nxt[NPLY];     // end of moves at this ply
    MLPTRI = &(PLYIX[NPLY]);      // linked list head
    MLPTRJ = MLPTRI->link_ptr;      // current move

    // Restore board to previous ply
    UNMOVE();
}

//***********************************************************
// ONE MOVE BOOK OPENING
// **********************************************************
// FUNCTION:   --  To provide an opening book of a single
//                 move.
//
// CALLED BY:  --  FNDMOV
//
// CALLS:      --  None
//
// ARGUMENTS:  --  None
//***********************************************************

void BOOK()
{
    // Set score to zero
    uint8_t *p = (uint8_t *)&SCORE;
    *(p+1) = 0;

    // Point to 4 individual first move book moves, in order 1.e4, 1.d4, 1...e5, 1...d5
    //  For each move only the bytes at MLFRP, MLTOP, MLFG respectively (from, to, flags)
    //  are stored (so 3 bytes per move)
    p = &BMOVES[0];

    // Adjust p so that MLFRP points at "from" (then "to", then "flags")
    p -= offsetof(ML,from);

    // Named pointers to each of the four book moves;
    uint8_t *e4=p, *d4=p+3, *e5=p+6, *d5=p+9;

    // If computer is White
    if( KOLOR == 0 )
    {

        // Get a random number
        uint8_t rand;
        callback_ldar(rand);

        // Play e4 or d4 randomly
        if( (rand&1) == 0 )
            BESTM = (ML *)e4;
        else
            BESTM = (ML *)d4;
    }

    // Else computer is Black
    else
    {
        uint8_t from = MLPTRJ->from;   // get "from" square for opponent's 1st move

        // Play d5 after all White first moves except a,b,c or e pawn moves
        bool play_d5 = true;
        if( from==SQ_a2 || from==SQ_b2 || from==SQ_c2 || from==SQ_e2 )
            play_d5 = false;
        if( play_d5 )
            BESTM = (ML *)d5;
        else
            BESTM = (ML *)e5;
    }
}

//
//  Omit some Z80 User Interface code, eg
//  user interface data including graphics data and text messages
//  Also macros
//      CARRET, CLRSCR, PRTLIN, PRTBLK and EXIT
//  and functions
//      DRIVER and INTERR
//

//***********************************************************
// COMPUTER MOVE ROUTINE
//***********************************************************
// FUNCTION:   --  To control the search for the computers move
//                 and the display of that move on the board
//                 and in the move list.
//
// CALLED BY:  --  DRIVER
//
// CALLS:      --  FNDMOV
//                 FCDMAT
//                 MOVE
//                 EXECMV
//                 BITASN
//                 INCHK
//
// MACRO CALLS:    PRTBLK
//                 CARRET
//
// ARGUMENTS:  --  None
//***********************************************************

void CPTRMV()
{

    //  Select best move
    FNDMOV();

    // Save best move
    MLPTRJ = BESTM;

    // Make the move
    MOVE();

    // Toggle color
    TOGGLE(COLOR);
}

//
//  Omit some more Z80 user interface stuff, functions
//  EXECMV, BITASN, FCDMAT, TBPLCL, TBCPCL, TBPLMV and TBCPMV,
//  PLYRMV, ASNTBI
//

//***********************************************************
// VALIDATE MOVE SUBROUTINE
//***********************************************************
// FUNCTION:   --  To check a players move for validity.
//
// CALLED BY:  --  PLYRMV
//
// CALLS:      --  GENMOV
//                 MOVE
//                 INCHK
//                 UNMOVE
//
// ARGUMENTS:  --  Returns flag in register A, 0 for valid
//                 and 1 for invalid move.
//
// Parameters: Opponent's move as two squares
// Returns:    bool move_is_valid
//             Makes move internally if it is valid
//***********************************************************
bool VALMOV( uint8_t from, uint8_t to )
{
    // Return bool ok
    bool ok=false;

    //  Save last move pointer
    ML *mlptrj_save = MLPTRJ;

    // Set user color to opposite of computer's color
    COLOR = IS_WHITE(KOLOR) ? BLACK : WHITE;

    // Load move list index
    ML_HEAD *p = PLYIX;
    p--;
    MLPTRI = p;

    // Next available list pointer
    ML *ml = MLIST;
    ml += 1024/sizeof(ML);      // Just point beyond the PLY 1 part of the move list
                                //  FNDMOV() is not running so we don't have to worry
                                //  that we are overwriting anything relevant or still
                                //  in scope.
    MLNXT = ml;

    // Generate opponent's moves
    GENMOV();

    // Search for move
    for(;;)
    {

        // Move found ?
        if( from == ml->from && to == ml->to )
            break;  // yes

        //  Pointer to next list move
        ml = ml->link_ptr;
        if( ml == 0 )   // at end of list ?
        {

            // Invalid move, restore last move pointer
            MLPTRJ = mlptrj_save;
            return ok;  // false
        }
    }

    //  Save opponents move pointer
    MLPTRJ = ml;

    //  Make move on board array
    MOVE();

    //  Was it a legal move ?
    bool inchk = INCHK(COLOR);
    ok = !inchk;
    if( !ok )
    {

        // Not legal so Undo move on board array
        UNMOVE();

        //  Restore last move pointer
        MLPTRJ = mlptrj_save;
    }
    return ok;
}

//
//  Omit some more Z80 user interface stuff, functions
//  CHARTR, PGIFND, MATED, ANALYS
//

//***********************************************************
// UPDATE POSITIONS OF ROYALTY
//***********************************************************
// FUNCTION:   --  To update the positions of the Kings
//                 and Queen after a change of board position
//                 in ANALYS.
//
// CALLED BY:  --  ANALYS
//
// CALLS:      --  None
//
// ARGUMENTS:  --  None
//***********************************************************

void ROYALT()
{

    // Clear royalty array
    POSK[0] = 0;
    POSK[1] = 0;
    POSQ[0] = 0;
    POSQ[1] = 0;

    // Board idx = a1 to h8 inclusive
    for( int idx=SQ_a1; idx<=SQ_h8; idx++ )
    {
        uint8_t piece = BOARDA[idx];

        // Update king or queen position if king or queen found
        if( (piece&7) == KING )
        {
            POSK[IS_BLACK(piece)?1:0] = idx;
        }
        else if( (piece&7) == QUEEN )
        {
            POSQ[IS_BLACK(piece)?1:0] = idx;
        }
    }

    // leave M1 at h8, not padding beyond h8 [probably not needed]
    M1 = SQ_h8;
}

//
//  Omit some more Z80 user interface stuff, functions
//  DSPBRD, BSETUP, INSPCE, CONVRT, DIVIDE, MLTPLY, BLNKER, EXECMV
//

};   //  end class Zargon


// How Sargon Works
// ================

/*

Sargon calculates good chess moves using the classic minimax and
alpha-beta algorithms.

Minimax
=======

To calculate a move by minimax, first we need a scoring function which
takes as input any chess position and provides as output a numerical
estimate of which side stands better and by how much.

With that in hand, to work out a good move in any position, generate
every move available, then score the positions arising after each move
and take the best (maximum). Now we not only have a provisional best
move, we have an improved and refined score for the opening position.
It will be a more accurate score than the static scoring function alone
provides.

That is already minimax, for 1 ply (or level). To go one ply deeper we
simply get refined scores rather than static scores for each of the
positions we reached at one ply. This process can be continued
indefinitely, the score of any position can be improved by replacing it
with the best score of any position that can be reached in one move. We
can't actually continue indefinitely, at a certain point (or depth) we
use the static scores from the scoring function instead of going yet
another ply deeper.

The net result is a tree of analysis, and the positions where we stop
looking deeper are called leaves. The static scores from those leaves
are backed up through each level of refinement until we have our final
score and final move at the root of the tree.

As we look deeper into a position we score White to play and Black to
play positions alternately at successive plies and so we are
alternately maximising and minimising the numeric score to find the
move at each level. The name minimax refers to alternately minimising
and maximising. It actually completely summarises a two ply search
where the program seeks to minimise the maximum the opponent can
achieve.

Alpha-Beta
==========

The score of every position in the tree of analysis is either a static
score at a leaf position or a backed up score anywhere else. So it
might seem we only need to apply the static analyser at the leaf
positions. It turns out though that ironically enough the fastest and
most efficient path to the final minimax score involves statically
scoring all the positions. We use an optimisation technique called
alpha-beta pruning that works wonders for minimax calculation
efficiency if the move lists in every position are roughly sorted from
strongest to weakest move using the static scoring function.

Alpha-beta pruning comes into play when analysing a move after at least
one alternative move has been fully analysed. Sargon does depth first
tree searching, so it lends itself to this, the very first move in
every move list at every level is fully analysed to maximum depth
before work starts on the second move. Imagine we've completed both the
first and second move and we are now working on the third move, working
through the list of replies to the third move searching for the best
reply. Alpha-beta asks of each reply, "does this reply already refute
the third move?" If the opponent can do at least as well as they are
doing against the best of the earlier alternatives (either the first or
second move) by playing that reply, then the third move is effectively
refuted and we can save time by skipping further replies and going
straight on to the fourth move.

The skipped replies each involve a whole (sub)tree of analysis, so
this can be tremendously effective, but only if good alternatives tend
to be analysed first, and in turn good replies to those alternatives
are also analysed first.

Tracing Sargon's Processing
===========================

I have added a trace facility to Zargon that allows us to trace the
progress of the move calculation algorithm by showing the state of the
analysis tree as it develops. The main trace function is tracef(),
it can be found in file trace.cpp.

Sargon uses a very simple and efficient system to store the move tree
effectively as a single long list of moves. The list is divided into
sections. Ply 1 moves come first, then ply 2, then ply 3 etc. Although
the sections have different lengths they don't ever need to be shifted
around or reallocated in any way. The ply 1 moves are laid down first
and remain unchanged for the entire calculation. The ply 2 moves are
stacked into place immediately after ply 1. The entire section of old
ply 2 moves are popped off the stack and replaced with new ply 2 moves
as each ply 1 move is considered in turn. One set of ply 2 moves hosts
a series of ply 3 sections in the same way. And so it continues to any
required depth.

Our trace facility shows the sections of the move tree as lines of
descriptive text. The following discussion uses similar diagrams, with
simplifications and elaborations as it suits the explanation.

As mentioned, the generated moves are stored in one big list in memory.
The list starts with all the moves at ply 1. One and only one of those
moves is the current move, the list continues with all available ply 2
moves after the ply 1 current move is played. Then one of these ply 2
moves is the current move at that ply giving us a current position
after 2 moves and the list continues with all available ply moves in
that position.

Illustrative Example, Opening Moves
===================================

As an example, imagine Sargon is trying to calculate the best move in
the opening position, at depth 4 ply (with no opening book).

First it generates all the moves in the opening position and statically
sorts them in place using a linked list. This is provisional, rough
sorting that we later refine with search, but let's imagine it's pretty
smart and gives us an order like e4,d4,c4,Nf3 ... f3 (Is 1.f3 the worst
opening move? Not sure).

Then it internally "plays" the first move (so 1.e4) and generates and
sorts all the ply two moves after that. Hopefully something like
e5,c5,c6,e6,g6,Nf6. Remember all these moves are stored in one big
list, it's actually a very efficient way to build a move tree.

The process continues, again we "play" the first move in this ply 2 list
so we now have e4 e5 on the board, and we generate and sort all legal
moves at ply 3 storing them immediately after the ply 2 moves. Of
course we keep a stack of pointers to keep track of where each ply's
move list ends and the next ply's start. Now we have something at ply 3
like Nf3,Nc3,Bc4,f4... etc for the position after e4 e5. Next we play
Nf3 and generate the ply 4 moves after e4 e5 Nf3 adding them to the end
of the one big list (of course). At this point we deviate from the
process so far. We are now at ply 4, the specified search depth and we
don't sort the moves. Sorting at the earlier plies speeds up Alpha-Beta
pruning but isn't useful at the final ply so it's omitted to make
things as fast as possible.

This is a picture of how our big list looks now;

1: ->e4,d4,c4,Nf3,g3,b3,f4 ... f3
2: ->e5,c5,c6,e6,g6,Nf3,d6 ... b5
3: ->Nf3,Nc3,Bc4,f4,d4,c3,Be2 ... b4
4u: ->a5,a6,b5,b6 ... Ba3,Ne7,Nf6,Nh6

The u in 4u indicates unsorted, chess players will immediately recognise
the weird order, compared to the earlier plies.

Sargon keeps two stacks of ply pointers, one for the current location in
each ply (shown with ->) and one for the end of storage of each ply.

At the moment the current location corresponds to the start of each ply
list, but that situation is only temporary. Note that Sargon's end of
ply storage pointers don't correspond to the end of the sorted lines,
because the sort is performed in place with a linked list (the moves
themselves don't move, only the link pointers). So for example the end
of ply 1 storage will be after h4, the last move generated at ply 1.
The end of ply 4 storage will be after Nh6. Since ply 4 (and only ply
4) isn't sorted, the end of ply 4 storage does show in our diagram.

Sargon doesn't actually keep pointers to the start of the ply lists, it
doesn't need them. To trace and debug Sargon's workings it is useful to
have these pointers though, so there is now debug only code to
calculate these positions. Sargon does keep track of the end of the ply
lists of course, using a conventional NULL link pointer to indicate end
of list.

Returning to Sargon's depth 4 search for the best White opening move,
Sargon now statically evaluates each 'leaf' position after each ply 4
move in turn, to find the best such Black move. The score of this best
move becomes the backed up (refined) score of White move Nf3 in the
sequence e4 e5 Nf3.

Ascending and Descending
========================

Up until now we've always been going in one direction, we've
been 'descending' down the tree. To make further progress it's now time
to do our first 'ascending' up the tree.

Sargon undoes Nf3 at ply 3 and plays Nc3, the second move of the ply 3
list instead. Then the old Nf3 ply 4 moves are efficiently flushed by
popping the last end of ply storage pointer off the stack and using
that location to generate and store a new list of Nc3 ply 4 moves.

Sargon evaluates all these ply 4 moves to get a backed up score for Nc3
in the sequence e4 e5 Nc3.

I'm sure you see where this is going. Sargon rinses and repeats until it
has backed up scores for all of Nf3, Nc3, Bc4 etc. The best score for
that White move establishes the backed up score for Black move e5 in
the sequence e4 e5.

Then Sargon will undo e5 and try c5 instead. That will require a new ply
3 list for the first time, and a whole series of ply 4 lists. But
eventually we get the score for c5 then all the other ply 2 moves
yielding the best Black reply to e4 which establishes the score for
e4.

Once that's done Sargon will undo e4 and try d4 at ply 1, and for the
first time we get a new ply 2 list, and of course many ply 3 lists and
many many ply 4 lists.

A bit later still, the moves in memory will look like this;

1: e4,d4,->c4,Nf3,g3,b3,f4 ... f3
2: Nf6,->e5,c5,e6,c6,d6,g6 ... f6
3: g3,->Nc3,e3 ... f4
4u: a5,a6,b5,->b6 ... Ba3,Ne7,Nf6,Nh6

Note that Sargon is done with the moves before arrows. So 1.e4 and 1.d4
have been completely analysed, that is their final backed up score has
been established, and the best one kept (this diagram doesn't show the
scores of 1.e4 or 1.d4 so we don't know which one is the best move so
far).

At ply 2 c4 Nf6 has been completely analysed and its final backed up
score established. This means that we have a partial score for 1.c4, it
will be the score of c4 Nf6 or worse if Sargon finds a better reply
than Nf6. Sargon is currently working on c4 e5 to see if it is better
than c4 Nf6. If c4 e5 is better than c4 Nf6 then we know the score for
1.c4 will be score of c4 e5 or worse. This is minimax, the score of
1.c4 gets worse as the score to the responses to 1.c4 get better.

Note that the final backed up scores of each of c4 e5 g3 and c4 e5 Nc3
a5 and c4 e5 Nc3 a6 and c4 e5 Nc3 b5 have all been established as we
work on the partially complete c4 e5 score. Every node in the tree is
either completely backed up (we know it's score), partially backed
up (we know it's score is equal to or worse than the best score found
so far), or it's provisional (only the static score has been
calculated).

To track partial and complete scores we only need to store the best
score at each ply, so for this 4 ply search we need an array of four
scores.

If we imagine the 1.d4 score is better than the 1.e4 score then the
entry in the array for ply 1 is the score for 1.d4.

The entry in the array for ply 2 is the c4 Nf6 score. It will be
replaced by the score of c4 e5 if c4 e5 scores better than c4 Nf6.

The entry in the array for ply 3 is the c4 e5 g3 score. It will be
replaced by the score of c4 e5 Nc3 if c4 e5 Nc3 scores better than c4
e5 g3.

The entry in the array for ply 4 is whichever one of the c4 e5 Nc3 a5,
c4 e5 Nc3 a6, c4 e5 Nc3 b5 scores is best. It might be about to be
replaced by the score of c4 e5 Nc3 b6 if that turns out to be the best
ply 4 score so far.

So the ply 1 score is the best opening position score (so far), the ply
2 score is the best c4 score (so far) the ply 3 score is the best c4 e5
score so far, the ply 4 score is the best c4 e5 Nc3 score so far.

Sorry to belabour these points but a complete and clear understanding of
this process is essential to really understanding the Sargon code.

Now imagine that the score for c4 e5 when we finish the checking all the
backed up ply 3 White moves is great for Black (bad for White). Then
the score for c4 e5 replaces the score for c4 Nf6 at ply 2. But wait
there's more. We should also routinely compare this score to the ply 1
score above (currently the score for 1.d4). The score for 1.c4 is going
to be this (bad for White) score for 1.c4 e5 or even worse. So 1.c4 is
refuted already, it will not supplant 1.d4 we can abort the full
analysis of 1.c4 already and move on to 1.Nf3.

This is Alpha Beta pruning, the implementation is almost trivially easy
in Sargon - a real advantage over more conventional recursive
implementations of minimax and alpha-beta (which can be very mind
bending in my opinion).

A detail worth noting is that the alpha beta comparison is a better than
or equal comparison rather than a better than comparison (eg is c4 e5
better than or equal to d4?). This is an optimisation, it's worth
pruning c4 analysis now rather than continuing when we know c4 can
perhaps match d4 but definitely can't beat it.

It's important to understand that minimax and alpha-beta are inherently
recursive, even though Sargon doesn't use recursive function calls to
implement them. As previously mentioned one ply 2 section of moves hosts
multiple ply 3 sections of moves, just as the ply 1 section hosts
multiple ply 2 sections. If we were doing really deep search we might
have a ply 8 section hosting multiple ply 9 sections (each of which, in
its time will host .... ). This means, for example that Alpha-beta will
happily be applied to ply 9 replies to ply 8 moves that already have
fully backed up ply 8 alternatives.

Alpha beta often arises in routine exchanges. White to move can exchange
minor pieces for no nominal gain, only one Black piece can recapture.
When ply 1 is the capture, the ply 2 list will presumably start with
the recapture. The recapture will be completely analysed and will
establish the initial ply 1 score in the scoring table. The
alternatives to recapture will then be considered in turn but will
likely all be abandoned by Alpha-Beta very quickly because they are so
easy to refute (any White reply that keeps the free material).

Sargon keeps an array of best scores but it doesn't keep an array of
best moves - in other words it doesn't remember the variation that it
considers best play from the start position. Sargon was originally just
a player not an analyst, it just remembered the best move at ply
1 (1.d4 in the partially complete calculation we are following).

However we have extended the basic Sargon code to track the
PV (principal variation) but the algorithm is out of scope for this
introduction. (The algorithm is in sargon-pv.cpp and for what it's
worth it is now very simple and efficient, a great improvement over
the original work in Sargon-x86).

In the original Sargon code the comments talk of the Minimax comparison
being to the score one ply above, and the Alpha-Beta comparison being
to the score two plies above. This simply means the Minimax comparison
is establishing a score for a move by finding the best reply (one ply
difference between a move and its replies). At the same time the
Alpha-Beta comparison is checking the reply against the comparison
between the move and it's alternatives (one ply higher, so two plies
total) for each reply in turn to see whether that reply is sufficient
to refute the move early and allow us to abandon it without checking
any more replies.

The Score Table
===============

We have been considering this scenario;

1: [+0.3] e4,BESTM=d4,->c4,Nf3,g3,b3,f4 ... f3
2: [+0.4] Nf6,e5,->c5,e6,c6,d6,g6 ... f6
3: [+0.2] Nc3,->Nf3,g3,e3 ... h3
4u: [+1.1] a5,a6,b5,MLPTRJ->b6, ... Qb6,Qa5,Nf6,Nh6

The arrow -> indicators establish a node in the total tree of moves
arising from the initial position, currently that node is c4 c5 Nf3
b6.

I have added a few things compared to the earlier diagram of the same
scenario. The scoring table is shown in [brackets]. At ply 1 +0.3 is
the best score of the fully analysed first moves to date (so e4 and
d4). At ply 2 +0.4 is the best score of the fully analysed replies to
c4 to date (so c4 Nf6 and and c4 e5). At ply 3 +0.2 is the best score
of the fully analysed replies to c4 c5 to date (so c4 c5 Nc3 only). And
finally at ply 4 +1.1 is the best score of the fully analysed replies
to c4 c5 Nf3 to date (so c4 c5 Nf3 a5, c4 c5 Nf3 a6 and c4 c5 Nf3 b5).

We need to keep track of which particular move is associated with the
best score at ply 1 only, so that Sargon knows what move to play. I've
indicated that with BESTM= where BESTM is the name of the Sargon
variable used for this purpose. So d4 is the best move found to date,
with a fully backed up score of +0.3.

I've also added an indicator for the Sargon variable MLPTRJ (pointer
to the current move at the current depth).

We are not always at a leaf node like this of course. A bit later the
situation might look like this;

1: [+0.3] e4,BESTM=d4,c4,->Nf3,g3,b3,f4 ... f3
2: [+0.4] d5,Nf6,c5,e6,c6,MLPTRJ->d6,g6 ... f6

The node under consideration is now Nf3 d6. The score table and move
lists for plies 3 and 4 are not shown because the current values of
that data is irrelevant, Sargon has finished processing that
information, in the same way that it has finished with the e4, d4 and
c4 at ply 1 and d5 Nf6, c5, e6 and c6 at ply 2.

Compared to the previous picture, Sargon has finished with 1.c4 and it
evidently did not replace 1.d4 as the best move to date. So far 1.Nf3
is holding up as an alternative to 1.d4 with [+0.4] after processing
the replies d5, Nf6, c5, e6 and c6. This is the best score for Black,
so the smallest number. If any of these replies had been as good or
better for Black than +0.3 (so less than or equal to +0.3) then
1.Nf3 would have been considered refuted by Alpha-Beta pruning and
Sargon would have continued to 1.g3 immediately.

I'm using this example because of the familiarity of opening move
sequences, the actual scoring is not representative of Sargon at all,
it is not as subtle as these illustrative scores.

The Sargon algorithm will next generate a list of all White moves
available in the position after c4 d6 and sort them. It will then step
to the position after the first move in that list and generate all the
moves in that position etc. etc. In other words it will perform exactly
the same procedure in node c4 d6 to calculate the best move it can find
after that position as it performed, or strictly speaking is
performing, to calculate the best move in the starting position.
Although Sargon doesn't implement the minimax search using a function
calling itself, it is in essence a recursive algorithm.

Pseudo Code
===========

Putting these ideas together gives us FNDMOV() (calculate best move)
pseudo code, the heart of Sargon. This pseudo code ignores some
details, including an extra ply beyond PLYMAX whenever a move gives
check, to check for checkmate;

Set NPLY = 1 and generate move ply 1 list
If not at max ply, score and sort the moves
Loop through the current move list
     If no more moves in move list
        If NPLY == 1 return
        Get SCORE (a) from score ply table and Ascend (NPLY--, undo move)
     Else if more moves in move list
        Make the move
        If not yet at max depth
            Generate moves at next ply and Descend (NPLY++)
            If not at max ply, score and sort the moves
            Continue loop to iterate through the new move list
        Else if max depth
            Evaluate SCORE (b) at leaf node using POINTS()
            Unmake the move
    SCORE available, from (a [bubble up]) or (b [leaf])
    If score is better or equal to score above in the score ply table
        Alpha Beta cutoff, Ascend (NPLY--, undo move). This abandons
         the current move list, this reply has refuted the current
         move a ply higher. That move will not be the best move at
         that ply, we prefer a previously analysed alternative and
         its final score. There is no need to analyse the other
         replies in the current move list.
    Else if score is better than score in current score ply table
        Update score ply table
        If NPLY == 1
             Update best move found to date, if it gives mate return
End loop

Score Representation
====================

Sargon does not use floating point to score positions of course (I used
it in my example above for illustrative purposes only). In fact the
Sargon points system is squeezed into 1 byte of dynamic range, for ease
of programming on Z80. Zargon retains this, but some useful
simplification could be achieved by changing to int16 or int32
representaton. For now the 1 byte system is retained and the details
break down as follows;

Initially the score is calculated as a signed 8 bit integer. Such values
are intrinsically limited to the range -128 to 127, Sargon uses almost
all of this range for its points calculation (specifically -126 to
126).

The value is calculated as 4*LIMIT(30,material) + LIMIT(6,board_control)
The LIMIT(n,x) function is a saturation function that returns either
the value of x, or n if x is greater than n, or -n if x is less than
-n. Therefore initially at least scores are constrained to the range
-126 to 126 (because 4*30+6 = 126). More positive scores favour White.

Material and board control are calculated separately. Board control is
the number of squares controlled, material is the amount of material
(using a 1,3,3,5,9 convention) in half pawns. Both of these are 'net'
values. In fact two netting calculations are made for each variable,
first a White minus Black subtraction, then a relative to initial
position calculation, i.e. a current position minus initial position
subtraction.

So the material and board control variables are effectively extra
material gained by White and extra board control gained by White.
Negative numbers indicate gains by Black. If we used absolute numbers
instead of relative numbers the tiny dynamic range of a one byte number
would saturate if one side had a massive advantage in the starting
position, and Sargon would calculate more or less random moves instead
of trying to make (or resist) further progress.

Importantly, Sargon uses a rudimentary SOMA (Swopping Off Material
Analyzer, see routine XCHNG() and the pin and attack list routines that
enable it to do its work) to adjust the material count to reflect
material that's en-prise. This is an attempt to calculate complete
routine material exchanges in the absense of extra plies that could do
that more comprehensively and accurately. It attempts to account for at
least some pins but it is of course vulnerable to zwichenzugs and other
tactical nuances messing up its evaluations. This is an inevitable
downside of simple, fixed depth search.

The board control variable is also adjusted somewhat, to encourage
castling for example. In general though the Sargon static analyser is
pretty simple, basically a material calculation plus a few adjustments
(as I mentioned earlier, it is not subtle).

The Minimax and Alpha Beta algorithms operate on unsigned 8 bit scores
rather than signed 8 bit scores. The main reason for this is that the
Z80 can compare unsigned 8 bit numbers more efficiently than signed 8
bit numbers. To get the unsigned scores, Sargon adds 128 to the score,
shifting range -126 to 126 into the unsigned range 2 to 254 (midpoint
128). A second reason for this is that it is convenient for zero to be
a sentinel value rather than a valid score value.

In the original Z80 code Sargon somewhat confusingly uses the Z80 negate
opcode to operate on these numbers that it is clearly treating as
unsigned 8 bit values. This confused me for a very long time! It turns
out that negating signed integers is accomplished by the neat
'twos complement' trick of inverting every bit and adding 1. This does
something useful even if we are treating our bits as an unsigned
integer;

0 -> 0         (0x00 -> 0x00)
1 -> 255       (0x01 -> 0xff)
2 -> 254       (0x02 -> 0xfe)
3 -> 253       (0x03 -> 0xfd)
...
127 -> 129     (0x7f -> 0x81)
128 -> 128     (0x80 -> 0x80)
129 -> 127     (0x81 -> 0x7f)
...
253 -> 3       (0xfd -> 0x03)
254 -> 2       (0xfe -> 0x02)
255 -> 1       (0xff -> 0x01)

So for our purposes 'negate' does a chesswise negate on the scores,
scores that are good for White and bad for Black are flipped around to
be good for Black and bad for White. I will subsequently use the word
'flip' rather than 'negate', because I don't like to talk about negating
unsigned numbers!

The material and board control algorithm generates scores in the range
2-254 as we have seen. Score values 1 and 255 are used to indicate mate
for one side or the other. Both values are required so that flipping
the mating score is possible, if White has a mating advantage Black has
a corresponding mating disadvantage and vice-versa. 0 is reserved as a
sentinel, usually to indicate a score that has not yet been
calculated.

It can be very confusing accounting for which way around scores are in
any given scenario. A score of 128 always corresponds to 0.0. But
127 (or 129) might mean a 1/8 pawn advantage to White, or Black, or the
side to move, or the other side (not to move) at different points in
the algorithm.

Let's illustrate the conventions used with the ply diagram we have been
using, with the original example we started with; the starting position
of standard chess after reaching the first leaf position e4,e5,Nf3,a5.
Remember the perhaps unexpected move a5 is due to the leaf nodes not
being sorted. The annotations this time highlight which way around the
unsigned 8 bit scoring is.

0: (B) [0]
1: W [bigger_is_better score] (smaller_is_better: ->e4,d4,c4,Nf3,g3,b3,f4 ... f3)
2: B [bigger_is_better score] (smaller_is_better: ->e5,c5,c6,e6,g6,Nf3,d6 ... b5)
3: W [bigger_is_better score] (smaller_is_better: ->Nf3,Nc3,Bc4,f4,d4,c3,Be2 ... b4)
4u: B [bigger_is_better score] (smaller_is_better: ->a5,a6,b5,b6 ... Nh6)

I've added ply 0, the root position. There is no ply 0 move list, but
there is a ply 0 score that stays at 0 (sentinel value) through the
whole algorithm. Strictly speaking it would be consistent to assign it
with a bigger is better score for Black (so smaller is better score for
White) for the root position at the very end once Sargon has calculated
and scored the move it is going to play at ply 1.

I am using conventional C arrays to implement these data structures so
they are quite properly 0 based, and unfortunately the 0th element of
the move lists is wasted. The variable NPLY serves as the index into
the score table and the move lists.

I have labelled the plies explicitly with an alternating colour W(hite),
B(lack), W, B etc. Ply 0 the root ply gets the Black label for
consistency with the alternating pattern, you can think of it as a
virtual Black move creating the start position for Ply 1 where it is
White to play.

The move lists are sorted according to the static position evaluation
scores, these use the smaller is better convention as shown so the best
static scores have the lowest numbers and are listed first. Perhaps I
should mention again that the Sargon static evaluator is nowhere near
good enough to determine opening move ordering as plausible as the
opening moves I list here, it's illustrative only! Don't worry, a
realistic actual example is not too far away.

If Sargon is playing Black the ply labels are reversed and the static
move scores flipped so they are still smallest number is better, and
the ply table scores still have the bigger is better convention;

0: (W) [0]
1: B [bigger_is_better score] (smaller_is_better: ...
2: W [bigger_is_better score] (smaller_is_better: ...
3: B [bigger_is_better score] (smaller_is_better: ...
4u: W [bigger_is_better score] (smaller_is_better: ...

With these ideas now hopefully firmly established we can now nail down
the numerical conventions at the heart of the Sargon FNDMOV()
algorithm. From the pseudo code previously we have;

SCORE available, from (a [backing up]) or (b [leaf])
If score is better or equal to score above in the score ply table
    Alpha Beta cutoff, Ascend (NPLY--, undo move). This abandons
     the current move list, this reply has refuted the current
     move a ply higher. That move will not be the best move at
     that ply, we prefer a previously analysed alternative and
     its final score. There is no need to analyse the other
     replies in the current move list.
Else if score is better than score in current score ply table
    Update score ply table

The specific comparison calculations are as follows;

score_smaller_is_better available, from (a backing up) or (b leaf)
If score_smaller_is_better <= bigger_is_better score in table one ply above
    Alpha Beta cutoff
Else
    Flip score_smaller_is_better => score_bigger_is_better
    If score_bigger_is_better > bigger_is_better score in ply table
        bigger_is_better score in ply table = score_bigger_is_better

The 'if score_smaller_is_better <= bigger_is_better' comparison makes
sense because these are adjacent plies which correspond to different
sides to move. So for example if score_smaller_is_better is for a White
ply it is also a score_bigger_is_better type score for Black and can be
directly compared to a Black ply score_bigger_is_better score.

The 0 value at ply 0 in the score table serves to allow us to avoid a
check for ply 2 or greater when doing an Alpha Beta check, that would
be unnecessary code in the hot path. Instead we just have a
harmless 'is score_smaller_is_better <= 0' check at ply 1 which never
triggers and only executes comparitively rarely (for every N ply 1
operations there are N*N ply 2 operations, N*N*N ply 3 operations
etc.).

Detailed Working Example
========================

Just for the really dedicated here is a simple working PLYMAX=2
example.

The test FEN is '8/8/k4rpr/4N1p1/5p1p/3b4/PP6/K7 w - - 0 1'
White to move;

    ........
    ........
    k....rpr
    ....N.p.
    .....p.p
    ...b....
    PP......
    K.......

White has a knight and two pawns versus Black's two rooks, bishop and
four pawns and for the record is totally lost. But White does have two
sensible material winning moves, and the example shows Sargon selecting
the best, or at least the greediest, of those with a PLYMAX = 2
calculation. The two good moves are Ne5xBd3 grabbing a free piece and
Ne5-g4 forking the two rooks and actually winning a whole rook not just
an exchange. I've organised the pawns to avoid the Black rooks
defending each other or giving checks. In fact the example position is
chosen to avoid all complications. There are just the two useful
initial White moves, all other moves for both sides are just do nothing
moves or simple one move material losing blunders.

The static evaluator ranks Ne5xBd3 grabbing the piece as best which is
no surprise. The static evaluator does notice the merit of Ne5-g4
forking the rooks with its 'points won' mechanism, but it conservatively
rates this as worth about half the potential material gain (so half a
rook) since without search it cannot be sure the defending side
cannot defuse the fork with tactics. So Ne5-g4, which minimax ultimately
judges to be the best move is initially ranked second by the static
analyser, followed by all the do nothing moves and blunders.

The section 'Working examples of POINTS() calculation' below uses
positions from this example to illustrate the details of the scoring
calculation.

The following is edited extracts from the debug log, with a descriptive
annotation after each extract.

4> Nxd3 f3 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=154, score_bigger_is_better=102, ply score=0)
1: [0]  (a1b1) ->Nxd3(102) Ng4(110) a3(128) a4(128) b3(128) b4(128) Nf3(128) Nd7(130) Nf7(148) Nxg6(148) Nc4(156) Nc6(156)
2u: [0]  MLPTRJ->f3(154) h3(0) g4(0) Kb7(0) Kb5(0) Ka7(0) Ka5(0) Kb6(0) Rf7(0) Rf8(0) Rf5(0) Re6(0) Rd6(0) Rc6(0) Rb6(0) Rh7(0) Rh8(0) Rh5(0)

Start considering replies to 1.Nxd3. Only a two ply search so we are
immediately at the unsorted leaf nodes. The first one is 1...f3 it
scores 154 (smaller_is_better for Black, which when flipped equals
102 bigger_is_better for Black). This establishes the initial
bigger_is_better score to beat as 102 in the ply 2 table.

41> Nxd3 Rd6 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=150, score_bigger_is_better=106, ply score=102)
1: [0]  (a1b1) ->Nxd3(102) Ng4(110) a3(128) a4(128) b3(128) b4(128) Nf3(128) Nd7(130) Nf7(148) Nxg6(148) Nc4(156) Nc6(156)
2u: [102]  f3(154) h3(154) g4(154) Kb7(154) Kb5(154) Ka7(154) Ka5(154) Kb6(154) Rf7(154) Rf8(154) Rf5(154) Re6(154) MLPTRJ->Rd6(150) Rc6(0) Rb6(0) Rh7(0) Rh8(0) Rh5(0)

Continue considering replies to 1.Nxd3. The first 12 replies are all do
nothing moves that score 102, the 13th is 1...Rd6 which at least
attacks the knight so it scores slightly better with 106.

59> Nxd3 Alpha-beta dummy check, never cuts off at ply 1
1: [0]  (a1b1) MLPTRJ->Nxd3(102) Ng4(110) a3(128) a4(128) b3(128) b4(128) Nf3(128) Nd7(130) Nf7(148) Nxg6(148) Nc4(156) Nc6(156)

60> Nxd3 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=106, score_bigger_is_better=150, ply score=0)
1: [0]  (a1b1) MLPTRJ->Nxd3(102) Ng4(110) a3(128) a4(128) b3(128) b4(128) Nf3(128) Nd7(130) Nf7(148) Nxg6(148) Nc4(156) Nc6(156)

We now have a backed up score for Nxd3, the first move in the move list
for the root position. The backed up score is the score of the best
replies, it's score_bigger_is_better=106 when it's a Black reply score
but score_smaller_is_better=106 for the White move Black is replying
to. Notice that its score_smaller_is_better of 106 is slightly
different to its static score of 102. At ply 1 we never do an alpha
beta cutoff, we aren't considering replies to a move that alpha beta
can refute.

Nxd3 does establish the score of the move to beat at ply 1. It is
106 (smaller_is_better) and 150 (bigger_is_better)

65> Ng4 Bc4 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=165, score_bigger_is_better=91, ply score=0)
1: [150]  (a1b1) BESTM->Nxd3(102) ->Ng4(110) a3(128) a4(128) b3(128) b4(128) Nf3(128) Nd7(130) Nf7(148) Nxg6(148) Nc4(156) Nc6(156)
2u: [0]  MLPTRJ->Bc4(165) Bb5(0) Be4(0) Bf5(0) Bc2(0) Bb1(0) Be2(0) Bf1(0) f3(0) h3(0) Kb7(0) Kb5(0) Ka7(0) Ka5(0) Kb6(0) Rf7(0) Rf8(0) Rf5(0) Re6(0) Rd6(0) Rc6(0) Rb6(0) Rh7(0) Rh8(0) Rh5(0)

Start considering replies to 1.Ng4. Only a two ply search so we are
immediately at the unsorted leaf nodes. The first one is 1...Bc4 and it
establishes 91 as the (unimpressive!) initial score_bigger_is_better to
beat.

72> Ng4 Be4 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=164, score_bigger_is_better=92, ply score=91)
1: [150]  (a1b1) BESTM->Nxd3(102) ->Ng4(110) a3(128) a4(128) b3(128) b4(128) Nf3(128) Nd7(130) Nf7(148) Nxg6(148) Nc4(156) Nc6(156)
2u: [91]  Bc4(165) Bb5(167) MLPTRJ->Be4(164) Bf5(0) Bc2(0) Bb1(0) Be2(0) Bf1(0) f3(0) h3(0) Kb7(0) Kb5(0) Ka7(0) Ka5(0) Kb6(0) Rf7(0) Rf8(0) Rf5(0) Re6(0) Rd6(0) Rc6(0) Rb6(0) Rh7(0) Rh8(0) Rh5(0)

1...Be4 is a marginal one point improvement over 1...Bc4, 91 becomes 92
but so far the replies to 1...Ng4 are unimpressive,

97> Ng4 Kb7 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=163, score_bigger_is_better=93, ply score=92)
1: [150]  (a1b1) BESTM->Nxd3(102) ->Ng4(110) a3(128) a4(128) b3(128) b4(128) Nf3(128) Nd7(130) Nf7(148) Nxg6(148) Nc4(156) Nc6(156)
2u: [92]  Bc4(165) Bb5(167) Be4(164) Bf5(164) Bc2(168) Bb1(172) Be2(164) Bf1(169) f3(165) h3(165) MLPTRJ->Kb7(163) Kb5(0) Ka7(0) Ka5(0) Kb6(0) Rf7(0) Rf8(0) Rf5(0) Re6(0) Rd6(0) Rc6(0) Rb6(0) Rh7(0) Rh8(0) Rh5(0)

The 11th reply considered is 1...Kb7, marginal improvement 92->93

113> Ng4 Rf7 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=161, score_bigger_is_better=95, ply score=93)
1: [150]  (a1b1) BESTM->Nxd3(102) ->Ng4(110) a3(128) a4(128) b3(128) b4(128) Nf3(128) Nd7(130) Nf7(148) Nxg6(148) Nc4(156) Nc6(156)
2u: [93]  Bc4(165) Bb5(167) Be4(164) Bf5(164) Bc2(168) Bb1(172) Be2(164) Bf1(169) f3(165) h3(165) Kb7(163) Kb5(164) Ka7(166) Ka5(166) Kb6(164) MLPTRJ->Rf7(161) Rf8(0) Rf5(0) Re6(0) Rd6(0) Rc6(0) Rb6(0) Rh7(0) Rh8(0) Rh5(0)

The 16th reply considered is 1...Rf7, marginal improvement 93->95

123> Ng4 Re6 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=159, score_bigger_is_better=97, ply score=95)
1: [150]  (a1b1) BESTM->Nxd3(102) ->Ng4(110) a3(128) a4(128) b3(128) b4(128) Nf3(128) Nd7(130) Nf7(148) Nxg6(148) Nc4(156) Nc6(156)
2u: [95]  Bc4(165) Bb5(167) Be4(164) Bf5(164) Bc2(168) Bb1(172) Be2(164) Bf1(169) f3(165) h3(165) Kb7(163) Kb5(164) Ka7(166) Ka5(166) Kb6(164) Rf7(161) Rf8(161) Rf5(163) MLPTRJ->Re6(159) Rd6(0) Rc6(0) Rb6(0) Rh7(0) Rh8(0) Rh5(0)

The 19th reply considered is 1...Re6, marginal improvement 95->97

136> Ng4 Rh7 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=158, score_bigger_is_better=98, ply score=97)
1: [150]  (a1b1) BESTM->Nxd3(102) ->Ng4(110) a3(128) a4(128) b3(128) b4(128) Nf3(128) Nd7(130) Nf7(148) Nxg6(148) Nc4(156) Nc6(156)
2u: [97]  Bc4(165) Bb5(167) Be4(164) Bf5(164) Bc2(168) Bb1(172) Be2(164) Bf1(169) f3(165) h3(165) Kb7(163) Kb5(164) Ka7(166) Ka5(166) Kb6(164) Rf7(161) Rf8(161) Rf5(163) Re6(159) Rd6(161) Rc6(159) Rb6(160) MLPTRJ->Rh7(158) Rh8(0) Rh5(0)

The 23rd reply considered is 1...Rh7, marginal improvement 97->98 All of
the replies are pretty much equivalent because they all leave a whole
rook en-prise.

145> Ng4 Alpha-beta dummy check, never cuts off at ply 1
1: [150]  (a1b1) BESTM->Nxd3(102) MLPTRJ->Ng4(110) a3(128) a4(128) b3(128) b4(128) Nf3(128) Nd7(130) Nf7(148) Nxg6(148) Nc4(156) Nc6(156)

146> Ng4 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=98, score_bigger_is_better=158, ply score=150)
1: [150]  (a1b1) BESTM->Nxd3(102) MLPTRJ->Ng4(110) a3(128) a4(128) b3(128) b4(128) Nf3(128) Nd7(130) Nf7(148) Nxg6(148) Nc4(156) Nc6(156)

The replies to Ng4 have all been considered and it has a backed up
smaller_is_better score of 98 (as for Nxd3 the backed up
smaller_is_better score is the best bigger_is_better score of the
replies). As always there is no Alpha-beta cutoff at ply 1.

Going one ply deeper has improved Ng4's static score_smaller_is_better
of 110 to 98, a more significant refinement than the Nxd3's 102 to 106.
So Ng4 usurps Nxd3 as the best move to date, a triumph indeed for
minimax.

150> a3 Bc4 refutes a3 Alpha-beta cutoff, score_smaller_is_better<=ply above: YES (score_smaller_is_better=148, Ng4 is ply above=158)
1: [158]  (a1b1) Nxd3(102) BESTM->Ng4(110) ->a3(128) a4(128) b3(128) b4(128) Nf3(128) Nd7(130) Nf7(148) Nxg6(148) Nc4(156) Nc6(156)
2u: [0]  MLPTRJ->Bc4(148) Bb5(0) Be4(0) Bf5(0) Bc2(0) Bb1(0) Be2(0) Bf1(0) f3(0) h3(0) g4(0) Kb7(0) Kb5(0) Ka7(0) Ka5(0) Kb6(0) Rf7(0) Rf8(0) Rf5(0) Re6(0) Rd6(0) Rc6(0) Rb6(0) Rh7(0) Rh8(0) Rh5(0)

Alpha Beta comes into its own now as the alternatives to best move 1.Ng4
are considered in turn. They are all quickly rejected, usually after
checking just one reply because any Black reply that simply keeps the
free material White is eschewing with a move other than 1.Ng4 is
sufficient to refute the White move. Here 1...Bc4 is sufficient to
refute 1.a3, even though 1...Bc4 actually blunders a bishop, even
that's better than losing a rook to 1.Ng4

154> a4 Bc4 refutes a4 Alpha-beta cutoff, score_smaller_is_better<=ply above: YES (score_smaller_is_better=148, Ng4 is ply above=158)
1: [158]  (a1b1) Nxd3(102) BESTM->Ng4(110) a3(128) ->a4(128) b3(128) b4(128) Nf3(128) Nd7(130) Nf7(148) Nxg6(148) Nc4(156) Nc6(156)
2u: [0]  MLPTRJ->Bc4(148) Bb5(0) Be4(0) Bf5(0) Bc2(0) Bb1(0) Be2(0) Bf1(0) f3(0) h3(0) g4(0) Kb7(0) (a6b5) Ka7(0) Ka5(0) Kb6(0) Rf7(0) Rf8(0) Rf5(0) Re6(0) Rd6(0) Rc6(0) Rb6(0) Rh7(0) Rh8(0) Rh5(0)

1...Bc4 is also sufficient to refute 1.a4, even though like 1.a3 Bc4 it
simply blunders a bishop.

... There are many more alpha-beta cutoffs of lame alternatives to Nxd3
    and Ng4 ...

285> Nc6 Bc4 refutes Nc6 Alpha-beta cutoff, score_smaller_is_better<=ply above: YES (score_smaller_is_better=121, Ng4 is ply above=158)
1: [158]  (a1b1) Nxd3(102) BESTM->Ng4(110) a3(128) a4(128) b3(128) b4(128) Nf3(128) Nd7(130) Nf7(148) Nxg6(148) Nc4(156) ->Nc6(156)
2u: [0]  MLPTRJ->Bc4(121) Bb5(0) Be4(0) Bf5(0) Bc2(0) Bb1(0) Be2(0) Bf1(0) f3(0) h3(0) g4(0) Kb7(0) Kb5(0) (a6a7) (a6a5) Kb6(0) Rf7(0) Rf8(0) Rf5(0) Re6(0) Rd6(0) Rxc6(0) Rh7(0) Rh8(0) Rh5(0)

1.Nc6 is the last alternative first move considered, it is a truly
terrible move blundering the knight instead of taking free material
like Nxd3 or winning material with a fork like Ng4. 1...Bc4 doesn't
blunder the bishop this time, although it doesn't take the knight
either. It is still more than sufficient to refute 1.Nc6 with
alpha-beta cutoff. Once all the ply 1 moves are considered, FNDMOV()
returns with its conclusion that the best move is 1.Ng4.

Fixing Sargon so it Prefers Quicker Mates
=========================================

One problem with unmodified Sargon is that it considers all mates to be
equal, a mate discovered at ply 3 is not weighted more highly than a
mate at ply 6 (say). It plays the mate it finds first, not the quickest
mate. This can be quite annoying and I was happy to apply a fairly
simple fix in Zargon. We start by modifying the basic points formula
slightly

   points = 4*LIMIT(29,material) + LIMIT(6,board control)

I decided distinguishing between 14.5 and 15 pawns of extra material is
rarely important (certainly not in any of my test positions). Note that
some of Sargon's material adjustment calculations do introduce half
pawn values, so 14.5 is not the same as 14, despite the basic 1,3,3,5,9
material convention.

The benefit of limiting to 29, rather than 30, is that the points values
are now in the range -122 to +122 (signed) and 6 to 250 (unsigned).
This makes room for additional mate sentinel values 254,253,252 and 251
and their corresponding flipped values 2,3,4 and 5.

The mate score at plies 1 and 2 remains 255/1. Then each pair of deeper
plies gets a slightly less powerful mating score. So 3 and 4 -> 254/2,
5 and 6 -> 253/3, 7 and 8 -> 252/4, 9 and higher -> 251/5. We can
allocate two plies to each mating score because White moves don't
compete against Black moves in minimax calculations so the same mating
score doesn't create a conflict.

Wikipedia Alpha-Beta Example Complete Trace
===========================================

I have belated decided to include a complete debug trace of the example
found in the Wikipedia article about the Alpha-Beta algorithm. I got
this working quite early in the Zargon development, but recently
(relatively to the time I wrote these words) I introduced the toggle
command to tracing so that we can see floating point pawn scores (as
well as Sargon unsigned 8 bit scores) in the traces. This new feature
means the debug shows Zargon executing this example rather nicely.

An important Sargon optimisation I have not mentioned at all to date
shows up in several places in this trace. Each entry in the ply score
table is calculated by scanning all moves at each ply for the best
scoring move. You might expect a routine comparison to the 'best so
far' score with the 'best so far' score being updated each time a
better move is found. And you would be right. From our pseudo code;

Else if score is better than score in current score ply table
    Update score ply table

What I haven't mentioned to date is the initial value of the best
score to date. It is not necessarily the obvious score of 0 (with
bigger_is_better convention). Instead it is current score two ply
higher (the nearest higher ply of the same colour). The idea is
that there is no point in finding worse scoring moves at lower
ply than moves we have already found at higher ply - they are
never going to 'win' the minimax competition.

An interesting example occurs on the Nf3 a6 Na3 a5 leg of the
example. Don't worry about the absurd moves and scores, we are
mapping the Wikipedia example onto the chess opening position,
and scoring the first move sequences generated with the Wikipedia
example scores. The relevant section is right at the end starting at
line 78;

78> Nf3 a6 Na3 Descending, initialise ply 4 score with ply 2 score -
1: [6.0]  Na3(0.0) BESTM->Nc3(0.0) ->Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [6.0]  MLPTRJ->Na3(0.0)

79> Nf3 a6 Na3 a5 Leaf node, score_smaller_is_better=5.0
1: [6.0]  Na3(0.0) BESTM->Nc3(0.0) ->Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [6.0]  ->Na3(0.0)
4u: [-]  MLPTRJ->a5(5.0)

80> Nf3 a6 Na3 a5 refutes Nf3 a6 Na3 Alpha-beta cutoff, score_smaller_is_better<=ply above: YES (score_smaller_is_better=5.0, Nc3 a6 Rb1 is ply above=6.0)
1: [6.0]  Na3(0.0) BESTM->Nc3(0.0) ->Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [6.0]  ->Na3(0.0)
4u: [-]  MLPTRJ->a5(5.0)

81> Nf3 a6 Na3 a5 ASCEND()
1: [6.0]  Na3(0.0) BESTM->Nc3(0.0) ->Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [6.0]  ->Na3(0.0)
4u: [-]  MLPTRJ->a5(5.0)

82> Nf3 a6 Na3 ASCEND()
1: [6.0]  Na3(0.0) BESTM->Nc3(0.0) ->Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [6.0]  MLPTRJ->Na3(0.0)

83> Nf3 a6 refutes Nf3 Alpha-beta cutoff, score_smaller_is_better<=ply above: YES (score_smaller_is_better=6.0, Nc3 is ply above=6.0)
1: [6.0]  Na3(0.0) BESTM->Nc3(0.0) ->Nf3(0.0)
2: [-]  MLPTRJ->a6(0.0) a5(0.0)

84> Nf3 a6 ASCEND()
1: [6.0]  Na3(0.0) BESTM->Nc3(0.0) ->Nf3(0.0)
2: [-]  MLPTRJ->a6(0.0) a5(0.0)

Ply 3 (white) gets initialised with Ply 1 (white's) current
score, which is 6.0 because Nc3 is the best move found so far
at Ply 1. At ply 4 we see Nf3 a6 Na3 a5 scoring 5.0 and Zargon
deciding that Nf3 a6 Na3 is therefore refuted by Nc3 a6 Rb1
which scored 6.0 at ply 3 (see line 80). Under normal
circumstances without the two ply away initialisation under
discussion here we would only expect alpha beta to refute
Nf3 a6 Na3 by an alternative move after Nf3 a6 but no such
alternatives have even been considered yet.

In line 80 I am a little worried that although in this example
"Nc3 a6 Rb1 is ply above=6.0" is basically true and correct,
will my trace code always present the right series of moves in
circumstances like this. Maybe I need to have another stage
of buffered move sequence strings per ply backing up ply table
values that are initialised like this. I tried to make such a
thing work bug couldn't (I git stashed it).

After Nf3 a6 there are no other options than Nf3 a6 Na3 so
6.0 bubbles up to be the score for Nf3 a6 and so Nf3 a6
goes on to refute Nf3 by alpha beta (line 83).

                             SCORE                                           MOVES

 0 MAX->                       6                                          (Nc3 is best)
                             _/|\_                                           _/|\_
                         ___/  |  \___                                   ___/  |  \___
                    ____/      |      \____                         ____/      |      \____
                   /           |           \                       /           |           \
 1 MIN->          3            6            5                    Na3          Nc3          Nf3
                 / \           |\          /#                    / \           |\          /#
                /   \          | \        / #                   /   \          | \        / #
 2 MAX->       5     3         6  7      5  8                 a6    a5        a6 a5     a6  a5
              / \     \       / \  \     |  ##                / \     \       / \  \     |  ##
             /   \     \     /   \  \    |  # #              /   \     \     /   \  \    |  # #
 3 MIN->    5     4     3   6     6  7   5  8  6           Rb1   Nf3   Rb1 Rb1  Nf3 Rb1 Na3 Na3 Nc3
           /|    /|#    |   |    /#  |   |  ##  #          /|    /|#    |   |    /#  |   |  ##  #
          / |   / | #   |   |   / #  |   |  # #  #        / |   / | #   |   |   / #  |   |  # #  #
 4       5  6  7  4  5  3   6  6  9  7   5  9  8  6     a5 b6 a5 b6 b5 a4  a5 a5 b6 a4  a5  a4 b6 a4

                            ^                                               ^
                            |                                               |
                            PV score = 600 centipawns                       PV = Nc3 a6 Rb1 a5

1> Na3 Descending, initialise ply 2 score with ply 0 score -
1: [-]  MLPTRJ->Na3(0.0) Nc3(0.0) Nf3(0.0)

2> Na3 a6 Descending, initialise ply 3 score with ply 1 score -
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  MLPTRJ->a6(0.0) a5(0.0)

3> Na3 a6 Rb1 Descending, initialise ply 4 score with ply 2 score -
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [-]  MLPTRJ->Rb1(0.0) Nf3(0.0)

4> Na3 a6 Rb1 a5 Leaf node, score_smaller_is_better=5.0
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [-]  ->Rb1(0.0) Nf3(0.0)
4u: [-]  MLPTRJ->a5(5.0) b6(-)

5> Na3 a6 Rb1 a5 does not refute Na3 a6 Rb1 by Alpha-beta cutoff, no alternative to Na3 a6 Rb1 yet
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [-]  ->Rb1(0.0) Nf3(0.0)
4u: [-]  MLPTRJ->a5(5.0) b6(-)

6> Na3 a6 Rb1 a5 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=5.0, score_bigger_is_better=-5.0, ply score=-)
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [-]  ->Rb1(0.0) Nf3(0.0)
4u: [-]  MLPTRJ->a5(5.0) b6(-)

7> Na3 a6 Rb1 a5 SCORE updated, score_bigger_is_better=-5.0
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [-]  ->Rb1(0.0) Nf3(0.0)
4u: [-5.0]  MLPTRJ->a5(5.0) b6(-)

8> Na3 a6 Rb1 b6 Leaf node, score_smaller_is_better=6.0
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [-]  ->Rb1(0.0) Nf3(0.0)
4u: [-5.0]  a5(5.0) MLPTRJ->b6(6.0)

9> Na3 a6 Rb1 b6 does not refute Na3 a6 Rb1 by Alpha-beta cutoff, no alternative to Na3 a6 Rb1 yet
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [-]  ->Rb1(0.0) Nf3(0.0)
4u: [-5.0]  a5(5.0) MLPTRJ->b6(6.0)

10> Na3 a6 Rb1 b6 is the best move if score_bigger_is_better > ply score: NO (score_smaller_is_better=6.0, score_bigger_is_better=-6.0, ply score=-5.0)
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [-]  ->Rb1(0.0) Nf3(0.0)
4u: [-5.0]  a5(5.0) MLPTRJ->b6(6.0)

11> Na3 a6 Rb1 b6 ASCEND()
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [-]  ->Rb1(0.0) Nf3(0.0)
4u: [-5.0]  a5(5.0) MLPTRJ->b6(6.0)

12> Na3 a6 Rb1 does not refute Na3 a6 by Alpha-beta cutoff, no alternative to Na3 a6 yet
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [-]  MLPTRJ->Rb1(0.0) Nf3(0.0)

13> Na3 a6 Rb1 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=-5.0, score_bigger_is_better=5.0, ply score=-)
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [-]  MLPTRJ->Rb1(0.0) Nf3(0.0)

14> Na3 a6 Rb1 SCORE updated, score_bigger_is_better=5.0
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [5.0]  MLPTRJ->Rb1(0.0) Nf3(0.0)

15> Na3 a6 Nf3 Descending, initialise ply 4 score with ply 2 score -
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [5.0]  Rb1(0.0) MLPTRJ->Nf3(0.0)

16> Na3 a6 Nf3 a5 Leaf node, score_smaller_is_better=7.0
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [5.0]  Rb1(0.0) ->Nf3(0.0)
4u: [-]  MLPTRJ->a5(7.0) b6(-) b5(-)

17> Na3 a6 Nf3 a5 does not refute Na3 a6 Nf3 Alpha-beta cutoff, score_smaller_is_better<=ply above: NO (score_smaller_is_better=7.0, Na3 a6 Rb1 is ply above=5.0)
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [5.0]  Rb1(0.0) ->Nf3(0.0)
4u: [-]  MLPTRJ->a5(7.0) b6(-) b5(-)

18> Na3 a6 Nf3 a5 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=7.0, score_bigger_is_better=-7.0, ply score=-)
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [5.0]  Rb1(0.0) ->Nf3(0.0)
4u: [-]  MLPTRJ->a5(7.0) b6(-) b5(-)

19> Na3 a6 Nf3 a5 SCORE updated, score_bigger_is_better=-7.0
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [5.0]  Rb1(0.0) ->Nf3(0.0)
4u: [-7.0]  MLPTRJ->a5(7.0) b6(-) b5(-)

20> Na3 a6 Nf3 b6 Leaf node, score_smaller_is_better=4.0
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [5.0]  Rb1(0.0) ->Nf3(0.0)
4u: [-7.0]  a5(7.0) MLPTRJ->b6(4.0) b5(-)

21> Na3 a6 Nf3 b6 refutes Na3 a6 Nf3 Alpha-beta cutoff, score_smaller_is_better<=ply above: YES (score_smaller_is_better=4.0, Na3 a6 Rb1 is ply above=5.0)
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [5.0]  Rb1(0.0) ->Nf3(0.0)
4u: [-7.0]  a5(7.0) MLPTRJ->b6(4.0) b5(-)

22> Na3 a6 Nf3 b6 ASCEND()
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [5.0]  Rb1(0.0) ->Nf3(0.0)
4u: [-7.0]  a5(7.0) MLPTRJ->b6(4.0) b5(-)

23> Na3 a6 Nf3 ASCEND()
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [5.0]  Rb1(0.0) MLPTRJ->Nf3(0.0)

24> Na3 a6 does not refute Na3 by Alpha-beta cutoff, no alternative to Na3 yet
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  MLPTRJ->a6(0.0) a5(0.0)

25> Na3 a6 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=5.0, score_bigger_is_better=-5.0, ply score=-)
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-]  MLPTRJ->a6(0.0) a5(0.0)

26> Na3 a6 SCORE updated, score_bigger_is_better=-5.0
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-5.0]  MLPTRJ->a6(0.0) a5(0.0)

27> Na3 a5 Descending, initialise ply 3 score with ply 1 score -
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-5.0]  a6(0.0) MLPTRJ->a5(0.0)

28> Na3 a5 Rb1 Descending, initialise ply 4 score with ply 2 score -5.0
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-5.0]  a6(0.0) ->a5(0.0)
3: [-]  MLPTRJ->Rb1(0.0)

29> Na3 a5 Rb1 a4 Leaf node, score_smaller_is_better=3.0
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-5.0]  a6(0.0) ->a5(0.0)
3: [-]  ->Rb1(0.0)
4u: [-5.0]  MLPTRJ->a4(3.0)

30> Na3 a5 Rb1 a4 does not refute Na3 a5 Rb1 by Alpha-beta cutoff, no alternative to Na3 a5 Rb1 yet
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-5.0]  a6(0.0) ->a5(0.0)
3: [-]  ->Rb1(0.0)
4u: [-5.0]  MLPTRJ->a4(3.0)

31> Na3 a5 Rb1 a4 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=3.0, score_bigger_is_better=-3.0, ply score=-5.0)
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-5.0]  a6(0.0) ->a5(0.0)
3: [-]  ->Rb1(0.0)
4u: [-5.0]  MLPTRJ->a4(3.0)

32> Na3 a5 Rb1 a4 SCORE updated, score_bigger_is_better=-3.0
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-5.0]  a6(0.0) ->a5(0.0)
3: [-]  ->Rb1(0.0)
4u: [-3.0]  MLPTRJ->a4(3.0)

33> Na3 a5 Rb1 a4 ASCEND()
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-5.0]  a6(0.0) ->a5(0.0)
3: [-]  ->Rb1(0.0)
4u: [-3.0]  MLPTRJ->a4(3.0)

34> Na3 a5 Rb1 does not refute Na3 a5 Alpha-beta cutoff, score_smaller_is_better<=ply above: NO (score_smaller_is_better=-3.0, Na3 a6 is ply above=-5.0)
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-5.0]  a6(0.0) ->a5(0.0)
3: [-]  MLPTRJ->Rb1(0.0)

35> Na3 a5 Rb1 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=-3.0, score_bigger_is_better=3.0, ply score=-)
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-5.0]  a6(0.0) ->a5(0.0)
3: [-]  MLPTRJ->Rb1(0.0)

36> Na3 a5 Rb1 SCORE updated, score_bigger_is_better=3.0
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-5.0]  a6(0.0) ->a5(0.0)
3: [3.0]  MLPTRJ->Rb1(0.0)

37> Na3 a5 Rb1 ASCEND()
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-5.0]  a6(0.0) ->a5(0.0)
3: [3.0]  MLPTRJ->Rb1(0.0)

38> Na3 a5 does not refute Na3 by Alpha-beta cutoff, no alternative to Na3 yet
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-5.0]  a6(0.0) MLPTRJ->a5(0.0)

39> Na3 a5 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=3.0, score_bigger_is_better=-3.0, ply score=-5.0)
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-5.0]  a6(0.0) MLPTRJ->a5(0.0)

40> Na3 a5 SCORE updated, score_bigger_is_better=-3.0
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-3.0]  a6(0.0) MLPTRJ->a5(0.0)

41> Na3 a5 ASCEND()
1: [-]  ->Na3(0.0) Nc3(0.0) Nf3(0.0)
2: [-3.0]  a6(0.0) MLPTRJ->a5(0.0)

42> Na3 Alpha-beta dummy check, never cuts off at ply 1
1: [-]  MLPTRJ->Na3(0.0) Nc3(0.0) Nf3(0.0)

43> Na3 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=-3.0, score_bigger_is_better=3.0, ply score=-)
1: [-]  MLPTRJ->Na3(0.0) Nc3(0.0) Nf3(0.0)

44> Na3 SCORE updated, score_bigger_is_better=3.0
1: [3.0]  MLPTRJ->Na3(0.0) Nc3(0.0) Nf3(0.0)

45> Nc3 Descending, initialise ply 2 score with ply 0 score -
1: [3.0]  BESTM->Na3(0.0) MLPTRJ->Nc3(0.0) Nf3(0.0)

46> Nc3 a6 Descending, initialise ply 3 score with ply 1 score 3.0
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  MLPTRJ->a6(0.0) a5(0.0)

47> Nc3 a6 Rb1 Descending, initialise ply 4 score with ply 2 score -
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [3.0]  MLPTRJ->Rb1(0.0) Nf3(0.0)

48> Nc3 a6 Rb1 a5 Leaf node, score_smaller_is_better=6.0
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [3.0]  ->Rb1(0.0) Nf3(0.0)
4u: [-]  MLPTRJ->a5(6.0)

49> Nc3 a6 Rb1 a5 does not refute Nc3 a6 Rb1 Alpha-beta cutoff, score_smaller_is_better<=ply above: NO (score_smaller_is_better=6.0, Na3 a5 Rb1 is ply above=3.0)
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [3.0]  ->Rb1(0.0) Nf3(0.0)
4u: [-]  MLPTRJ->a5(6.0)

50> Nc3 a6 Rb1 a5 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=6.0, score_bigger_is_better=-6.0, ply score=-)
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [3.0]  ->Rb1(0.0) Nf3(0.0)
4u: [-]  MLPTRJ->a5(6.0)

51> Nc3 a6 Rb1 a5 SCORE updated, score_bigger_is_better=-6.0
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [3.0]  ->Rb1(0.0) Nf3(0.0)
4u: [-6.0]  MLPTRJ->a5(6.0)

52> Nc3 a6 Rb1 a5 ASCEND()
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [3.0]  ->Rb1(0.0) Nf3(0.0)
4u: [-6.0]  MLPTRJ->a5(6.0)

53> Nc3 a6 Rb1 does not refute Nc3 a6 by Alpha-beta cutoff, no alternative to Nc3 a6 yet
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [3.0]  MLPTRJ->Rb1(0.0) Nf3(0.0)

54> Nc3 a6 Rb1 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=-6.0, score_bigger_is_better=6.0, ply score=3.0)
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [3.0]  MLPTRJ->Rb1(0.0) Nf3(0.0)

55> Nc3 a6 Rb1 SCORE updated, score_bigger_is_better=6.0
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [6.0]  MLPTRJ->Rb1(0.0) Nf3(0.0)

56> Nc3 a6 Nf3 Descending, initialise ply 4 score with ply 2 score -
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [6.0]  Rb1(0.0) MLPTRJ->Nf3(0.0)

57> Nc3 a6 Nf3 a5 Leaf node, score_smaller_is_better=6.0
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [6.0]  Rb1(0.0) ->Nf3(0.0)
4u: [-]  MLPTRJ->a5(6.0) b6(-)

58> Nc3 a6 Nf3 a5 refutes Nc3 a6 Nf3 Alpha-beta cutoff, score_smaller_is_better<=ply above: YES (score_smaller_is_better=6.0, Nc3 a6 Rb1 is ply above=6.0)
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [6.0]  Rb1(0.0) ->Nf3(0.0)
4u: [-]  MLPTRJ->a5(6.0) b6(-)

59> Nc3 a6 Nf3 a5 ASCEND()
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [6.0]  Rb1(0.0) ->Nf3(0.0)
4u: [-]  MLPTRJ->a5(6.0) b6(-)

60> Nc3 a6 Nf3 ASCEND()
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [6.0]  Rb1(0.0) MLPTRJ->Nf3(0.0)

61> Nc3 a6 does not refute Nc3 Alpha-beta cutoff, score_smaller_is_better<=ply above: NO (score_smaller_is_better=6.0, Na3 is ply above=3.0)
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  MLPTRJ->a6(0.0) a5(0.0)

62> Nc3 a6 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=6.0, score_bigger_is_better=-6.0, ply score=-)
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-]  MLPTRJ->a6(0.0) a5(0.0)

63> Nc3 a6 SCORE updated, score_bigger_is_better=-6.0
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-6.0]  MLPTRJ->a6(0.0) a5(0.0)

64> Nc3 a5 Descending, initialise ply 3 score with ply 1 score 3.0
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-6.0]  a6(0.0) MLPTRJ->a5(0.0)

65> Nc3 a5 Rb1 Descending, initialise ply 4 score with ply 2 score -6.0
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-6.0]  a6(0.0) ->a5(0.0)
3: [3.0]  MLPTRJ->Rb1(0.0)

66> Nc3 a5 Rb1 a4 Leaf node, score_smaller_is_better=7.0
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-6.0]  a6(0.0) ->a5(0.0)
3: [3.0]  ->Rb1(0.0)
4u: [-6.0]  MLPTRJ->a4(7.0)

67> Nc3 a5 Rb1 a4 does not refute Nc3 a5 Rb1 Alpha-beta cutoff, score_smaller_is_better<=ply above: NO (score_smaller_is_better=7.0, Nc3 a6 Rb1 is ply above=3.0)
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-6.0]  a6(0.0) ->a5(0.0)
3: [3.0]  ->Rb1(0.0)
4u: [-6.0]  MLPTRJ->a4(7.0)

68> Nc3 a5 Rb1 a4 is the best move if score_bigger_is_better > ply score: NO (score_smaller_is_better=7.0, score_bigger_is_better=-7.0, ply score=-6.0)
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-6.0]  a6(0.0) ->a5(0.0)
3: [3.0]  ->Rb1(0.0)
4u: [-6.0]  MLPTRJ->a4(7.0)

69> Nc3 a5 Rb1 a4 ASCEND()
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-6.0]  a6(0.0) ->a5(0.0)
3: [3.0]  ->Rb1(0.0)
4u: [-6.0]  MLPTRJ->a4(7.0)

70> Nc3 a5 Rb1 refutes Nc3 a5 Alpha-beta cutoff, score_smaller_is_better<=ply above: YES (score_smaller_is_better=-6.0, Nc3 a6 is ply above=-6.0)
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-6.0]  a6(0.0) ->a5(0.0)
3: [3.0]  MLPTRJ->Rb1(0.0)

71> Nc3 a5 Rb1 ASCEND()
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-6.0]  a6(0.0) ->a5(0.0)
3: [3.0]  MLPTRJ->Rb1(0.0)

72> Nc3 a5 ASCEND()
1: [3.0]  BESTM->Na3(0.0) ->Nc3(0.0) Nf3(0.0)
2: [-6.0]  a6(0.0) MLPTRJ->a5(0.0)

73> Nc3 Alpha-beta dummy check, never cuts off at ply 1
1: [3.0]  BESTM->Na3(0.0) MLPTRJ->Nc3(0.0) Nf3(0.0)

74> Nc3 is the best move if score_bigger_is_better > ply score: YES (score_smaller_is_better=-6.0, score_bigger_is_better=6.0, ply score=3.0)
1: [3.0]  BESTM->Na3(0.0) MLPTRJ->Nc3(0.0) Nf3(0.0)

75> Nc3 SCORE updated, score_bigger_is_better=6.0
1: [6.0]  BESTM->Na3(0.0) MLPTRJ->Nc3(0.0) Nf3(0.0)

76> Nf3 Descending, initialise ply 2 score with ply 0 score -
1: [6.0]  Na3(0.0) BESTM->Nc3(0.0) MLPTRJ->Nf3(0.0)

77> Nf3 a6 Descending, initialise ply 3 score with ply 1 score 6.0
1: [6.0]  Na3(0.0) BESTM->Nc3(0.0) ->Nf3(0.0)
2: [-]  MLPTRJ->a6(0.0) a5(0.0)

78> Nf3 a6 Na3 Descending, initialise ply 4 score with ply 2 score -
1: [6.0]  Na3(0.0) BESTM->Nc3(0.0) ->Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [6.0]  MLPTRJ->Na3(0.0)

79> Nf3 a6 Na3 a5 Leaf node, score_smaller_is_better=5.0
1: [6.0]  Na3(0.0) BESTM->Nc3(0.0) ->Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [6.0]  ->Na3(0.0)
4u: [-]  MLPTRJ->a5(5.0)

80> Nf3 a6 Na3 a5 refutes Nf3 a6 Na3 Alpha-beta cutoff, score_smaller_is_better<=ply above: YES (score_smaller_is_better=5.0, Nc3 a6 Rb1 is ply above=6.0)
1: [6.0]  Na3(0.0) BESTM->Nc3(0.0) ->Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [6.0]  ->Na3(0.0)
4u: [-]  MLPTRJ->a5(5.0)

81> Nf3 a6 Na3 a5 ASCEND()
1: [6.0]  Na3(0.0) BESTM->Nc3(0.0) ->Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [6.0]  ->Na3(0.0)
4u: [-]  MLPTRJ->a5(5.0)

82> Nf3 a6 Na3 ASCEND()
1: [6.0]  Na3(0.0) BESTM->Nc3(0.0) ->Nf3(0.0)
2: [-]  ->a6(0.0) a5(0.0)
3: [6.0]  MLPTRJ->Na3(0.0)

83> Nf3 a6 refutes Nf3 Alpha-beta cutoff, score_smaller_is_better<=ply above: YES (score_smaller_is_better=6.0, Nc3 is ply above=6.0)
1: [6.0]  Na3(0.0) BESTM->Nc3(0.0) ->Nf3(0.0)
2: [-]  MLPTRJ->a6(0.0) a5(0.0)

84> Nf3 a6 ASCEND()
1: [6.0]  Na3(0.0) BESTM->Nc3(0.0) ->Nf3(0.0)
2: [-]  MLPTRJ->a6(0.0) a5(0.0)


Working Examples of POINTS() Calculation
========================================

Refer to the 'How this works' section of function POINTS() to see how
Sargon scores positions. For examples of these calculations, here are
the POINTS() calculations for 5 positions from the 'Detailed Working
Example' above. The positions are the start position (ply 0), then
three ply 1 positions (after the two good moves and a gross material
losing blunder), then the ply 2 position after the PV (principle
variation = best line of play) which occurs after White forks Black's
rooks and Black accepts his lot, leaving one rook en-prise.

Start position
--------------

                BC   ML
White king a1    3   20
White pawn a2    1    2
White pawn b2    2    2
White knight e5  8    6
                ==   ==
                14   30

                BC   ML
Black king a6    5   20
Black pawn g6    2    2
Black pawn g5    2    2
Black pawn f4    2    2
Black pawn h4    1    2
Black bishop d3 10    5*
Black rook f6   10   10
Black rook h6    5   10
                ==   ==
                37   53

Adjustments that apply to MTRL and BRDC calculation are a
BRDC 6 point castling bonus for white and black (these net
out), and an asterisked 1 point MTRL deficit for an
en-prise bishop on d3.

MTRL = 30-53 = -23
BRDC = 14-37 = -23

These variables are always oriented as White minus
Black. They are used in the start position to
establish MV0 and BC0 then discarded.

So
MV0 = -23
BC0 = -23

The actual final points value for the base position,
including any other adjustments, is not needed but is
calculated and attached to whichever MLPTRJ move finished
off the previous FNDMOV() calculation. This is actually a
bug in the original Z80 Sargon because initial MLPTRJ
pointed at 0/NULL and so a byte was written into memory at
offset 6 to that. The simple fix is to just initialise
MLPTRJ to point at the move storage area.

Zargon now has now fixed this issue properly by getting
POINTS() to return the position score, that score is
not saved inappropriately and unnecessarily for the
base position.

Position after good move Nxd3
-----------------------------

White captures a free bishop

                BC   ML
White king a1    3   20
White pawn a2    1    2
White pawn b2    2    2
White knight d3  8    6
                ==   ==
                14   30

                BC   ML
Black king a6    5   20
Black pawn g6    2    2
Black pawn g5    2    2
Black pawn f4    2    2
Black pawn h4    1    2
Black rook f6   10   10
Black rook h6    5   10
                ==   ==
                27   48

Adjustments that apply to MTRL and BRDC calculation are a
BRDC 6 point castling bonus for white and black (these net
out).

MTRL = 30-48 = -18
BRDC = 14-27 = -13

Net material      = -18 - -23 = 5
Net board control = -13 - -23 = 10 (6 after LIMIT applied)

White has more material and more board control after
capturing a free bishop

Points = 4*5 + 6 = 26

White has improved from the base position by 26 points (26/8 pawns)

But score should be smaller is better for the side which just
moved, so negate score. Then add 128 to rescale.

Final score_smaller_is_better = -26 + 128 = 102

This value appears as the static score for Nxd3 in our trace
diagnostics for the 'Detailed Working Example' section.


Position after good move Ng4
----------------------------

White forks Black's rooks

                BC   ML
White king a1    3   20
White pawn a2    1    2
White pawn b2    2    2
White knight g4  6    6
                ==   ==
                12   30

                BC   ML
Black king a6    5   20
Black pawn g6    2    2
Black pawn g5    2    2
Black pawn f4    2    2
Black pawn h4    1    2
Black bishop d3 10    6
Black rook f6   10    9*
Black rook h6    5    9*
                ==   ==
                37   52

Adjustments that apply to MTRL and BRDC calculation are a
BRDC 6 point castling bonus for white and black (these net
out), and two asterisked 1 point MTRL deficits for the
en-prise rooks.

MTRL = 30-52 = -22
BRDC = 12-37 = -25

Net material      = -22 - -23 = 1
Net board control = -25 - -23 = -2

A PTSW (points won) adjustment is applied after the MTRL
and BRDC calculation. PTSW = 9/2=4, White has two independent
attacks on separate en-prise pieces, the lowest valued of
which is 9 points (including its previous en-prise 1 point
adjustment).

Adjusted net material = 1 + 4 = 5

White's rook fork is conservatively (as described in the POINTS()
'How this works' comment) valued as being worth about half a rook.

Points = 4*5 -2 = 18

White has improved 18 points (18/8 pawns) from the base position

But score should be smaller is better for the side which just
moved, so negate score. Then add 128 to rescale.

Final score_smaller_is_better = -18 + 128 = 110

This value appears as the static score for Ng4 in our trace
diagnostics for the 'Detailed Working Example' section. The
uncertainty of cashing in on a future fork of two rooks does
not outweigh simply capturing a free bishop at ply 1. So
Ng4 is ranked as the second best move after the ply 1 sort.


Position after blunder Nxg6
---------------------------

White captures a doubly protected pawn

                BC   ML
White king a1    3   20
White pawn a2    1    2
White pawn b2    2    2
White knight g6  6    5*
                ==   ==
                12   29

                BC   ML
Black king a6    5   20
Black pawn g5    2    2
Black pawn f4    2    2
Black pawn h4    1    2
Black bishop d3 10    6
Black rook f6   10   10
Black rook h6    5   10
                ==   ==
                35   52

Adjustments that apply to MTRL and BRDC calculation are a
BRDC 6 point castling bonus for white and black (these net
out), and an asterisked 1 point MTRL deficit for an
en-prise knight on g6.

MTRL = 29-52 = -23
BRDC = 12-35 = -23

Net material      = -23 - -23 = 0
Net board control = -23 - -23 = 0

Adjustments that apply after the MTRL and BRDC calculation
are as follows;

- PTSL = 5, the material profit available for capture next move
(discounted by 1 point because the knight's value has already
been discounted by 1 point for being en-prise in the material
calculation)
- PTSCK flag is set, indicating that the moved piece went to an
en-prise square
- PTSW = 0, White does not have at least two attacks on any
en-prise material, and if they did PTSCK would set this to zero
as punishment for a likely blunder.
- Net board control is set to zero (actually it was already
zero) another consequence of the PTSCK flag being set. Presumably
board control is considered irrelevant in the presence of apparent
tactical blunders.

Adjusted net material      = 0 - 5 = -5
Adjusted net board control = 0

White blunders his knight to capture a pawn. This is scored
as -5 points (rather than (3-1)/2 = 4 points) because White has
also lost the benefit of attacking the loose bishop he enjoyed
in the original position.

Points = 4*-5 + 0 = -20

White declined 20 points (20/8 pawns) from the base position

But score should be smaller is better for the side which just
moved, so negate score. Then add 128 to rescale.

Final score_smaller_is_better = 20 + 128 = 148

This value appears as the static score for Nxg6 in our trace
diagnostics for the 'Detailed Working Example' section.
Unsurprisingly it is very near to the end of the list of moves
after the ply 1 sort.

Position after PV Ng4 Rh7
-------------------------

Black accepts the loss of one of his forked rooks

                BC   ML
White king a1    3   20
White pawn a2    1    2
White pawn b2    2    2
White knight g4  6    6
                ==   ==
                12   30

                BC   ML
Black king a6    5   20
Black pawn g6    2    2
Black pawn g5    2    2
Black pawn f4    2    2
Black pawn h4    1    2
Black bishop d3 10    6
Black rook f6   10    9*
Black rook h7   11   10
                ==   ==
                43   53

Adjustments that apply to MTRL and BRDC calculation are a
BRDC 6 point castling bonus for white and black (these net
out), and an asterisked 1 point MTRL deficit for an
en-prise knight on g6.

MTRL = 30-53 = -23
BRDC = 12-43 = -31

Net material      = -23 - -23 = 0
Net board control = -31 - -23 = -8

A PTSL (points lost) adjustment is applied after the MTRL
and BRDC calculation. PTSL = 9, the material profit
available for capture next move (discounted by 1 point
because the rook's value has already been discounted by 1
point for being en-prise in the material calculation)

Adjusted net material      = 0 + 9
Adjusted net board control = -6 (after applying limit)

White wins a rook next move, these values are relative to White.
Black has improved their board control my moving the h6 rook to
h7 and a free rank (a rather futile gesture, but judged the best
of a bad lot).

Points = 4*9 - 6 = 30

White has improved 30 points (30/8 pawns) from the base position

Score should be smaller is better for the side which just
moved, which is Black this time. Bigger is better for White is
smaller is better for Black, so no need to negate the score.
Just add 128 to rescale.

Final score_smaller_is_better = 30 + 128 = 158

This value appears as the static score for Rh7 and the backed
up score for Ng4 (negated for the other side, so 98) in our trace
diagnostics for the 'Detailed Working Example' section. The
minimax backing up procedure has improved the smaller_is_better
score of Ng4 dramatically from 110 to 98, allowing Ng4 to
usurp Bxd3 as the best move in the position. The underlying
reason for the improvement is that the potential fork has
graduated to a realised fork winning a rook.

See Also
========

All Sargon functions are now decently commented to describe their
low level workings, but your attention is drawn in particular to
the following functions that are particularly complicated and
which I found especially confusing in the original Z80 Sargon.
I have added 'How this Works' sections to those functions to
supplement the material in this documentation;

ATKSAV()
XCHNG()
POINTS()
SORT()
FNDMOV()

*/


#endif
