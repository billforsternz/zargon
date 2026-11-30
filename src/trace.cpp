//
//  Was bridge.cpp (testing Bridge between Sargon-x86 and Zargon)
//  Now trace.cpp (trace and debug facilities for Zargon)
//

#include <string>
#include <vector>
#include <stdarg.h>  // For va_start, etc.
#include "util.h"
#include "trace.h"
#include "sargon-interface.h"
#include "zargon.h"

static thc::ChessPosition start_position;
static std::string show_node();

// Reference Sargon data structure
static Zargon &z = gbl_zargon;

// Sargon function names
#ifdef DEBUG_FUNC_CALLBACKS
const char *lookup[] =
{
    "null",
    "LDAR",
    "AFTER_GENMOV",
    "END_OF_POINTS",
    "AFTER_FNDMOV",
    "YES_BEST_MOVE",
    "NO_BEST_MOVE",
    "SUPPRESS_KING_MOVES",
    "ALPHA_BETA_CUTOFF",
    "PATH",
    "MPIECE",
    "ENPSNT",
    "ADJPTR",
    "CASTLE",
    "ADMOVE",
    "GENMOV",
    "ATTACK",
    "ATKSAV",
    "PNCK",
    "PINFND",
    "XCHNG",
    "NEXTAD",
    "POINTS",
    "MOVE",
    "UNMOVE",
    "SORTM",
    "EVAL",
    "FNDMOV",
    "ASCEND"
};

// For guided tests using function callbacks
void    callback_genmov();
uint8_t callback_points( bool &early_exit );
void    callback_admove( bool &early_exit );

// Misc debug and trace using Sargon functions
function_in_out::function_in_out( FUNC_ENUM fe )
{
    early_exit = false;
    saved_fe = fe;
    bool insist = false;
    if(      fe == FE_PATH ) return;
    else if( fe == FE_SORTM )  insist=true;
    else if( fe == FE_MOVE )   insist=true;
    else if( fe == FE_UNMOVE ) insist=true;
    else if( fe == FE_GENMOV ) { callback_genmov(); insist=true; }
    else if( fe == FE_POINTS ) { ret_val = callback_points(early_exit); }
    else if( fe == FE_ADMOVE ) { callback_admove(early_exit); }
    #ifdef DEBUG_FUNC_LOG
    log( fe, true, insist );
    #endif
}
function_in_out::~function_in_out()
{
    bool insist = false;
    if(      saved_fe == FE_PATH ) return;
    else if( saved_fe == FE_EVAL && z.NPLY>=z.PLYMAX )  insist=true;
    else if( saved_fe == FE_SORTM )  insist=true;
    else if( saved_fe == FE_MOVE )   insist=true;
    else if( saved_fe == FE_UNMOVE ) insist=true;
    #ifdef DEBUG_FUNC_LOG
    log( saved_fe, false, insist );
    #endif
}

void function_in_out::log( FUNC_ENUM fe, bool in, bool insist )
{
    if( insist )
    {
        bool diff=true;
        logf( "%s() %s", lookup[fe], in?"IN":"OUT"  );
    }
}
#endif

static int admove_count = 0;
static int admove_limit = 2;
static bool gbl_show_centipawns = false;
static std::vector<std::string> guide_moves;

void callback_start_position_register( const thc::ChessPosition &cp )
{
    start_position = cp;
}

void callback_guide_moves_register( std::string guide )
{
    guide_moves.push_back(guide);
}

void callback_guide_moves_clear()
{
    guide_moves.clear();
}

static bool restart_test;
static unsigned long tracef_count = 1;
bool callback_restart_test()
{
    bool yes_restart = restart_test;
    restart_test = false;
    if( yes_restart )
    {
        tracef_count = 1;
    }
    return yes_restart;
}

// tracef() - show progress of chess algorithm
#ifdef DEBUG_KEEP_TRACEF
void tracef( const char *fmt, ... )
{
    bool keep_going = true; // menu item toggle forces a repeat
    while( keep_going )
    {
        keep_going = false; // all except menu item toggle
        static bool suppress_output;
        static unsigned long debug_count;
        #ifdef DEBUG_SINGLE_STEP
        static bool free_run=false;
        #else
        static bool free_run=true;
        #endif
        if( suppress_output && free_run )
        {
            if( tracef_count == debug_count )
            {
                free_run = false;
                suppress_output = false;
                printf("\n");
            }
            else
            {
                tracef_count++;
                return;
            }
        }
        printf( "%lu> ", tracef_count );
        tracef_count++;
        std::string s = show_node();
        printf("%s ",s.c_str() );
        int size = (int)strlen(fmt) * 3;   // guess at size
        std::string str;
        va_list ap;
        for(;;)
        {
            str.resize(size);
            va_start(ap, fmt);
            int n = vsnprintf((char *)str.data(), size, fmt, ap);
            va_end(ap);
            if( n>-1 && n<size )    // are we done yet?
            {
                str.resize(n);
                break;
            }
            if( n > size )  // Needed size returned
                size = n + 1;   // For null char
            else
                size *= 4;      // Guess at a larger size
        }
        printf("%s",str.c_str() );
        std::string x2 = show_ply_chains( true );
        printf( "%s", x2.c_str() );
        printf( "\n" );
        static uint8_t target_ply;
        #ifdef DEBUG_SINGLE_STEP
        if( free_run )
        {
            if( (tracef_count-1) == debug_count )
                free_run = false;
            else if( z.NPLY==target_ply && target_ply!=0 )
            {
                target_ply = 0;
                free_run = false;
            }
        }
        if( !free_run )
        {
            printf( "q,d,t,r,[+/-]n[v],pn (quit,debug,toggle,run to end,goto n[verbose],goto ply)>" );
            char buf[80];
            buf[0] = '\0';
            fgets( buf, sizeof(buf)-2, stdin );
            if( buf[0]=='q' || buf[0]=='Q' )
            {
                exit(0);
                return;
            }
            if( buf[0]=='r' || buf[0]=='R' )
            {
                free_run = true;
                return;
            }
            if( buf[0]=='d' || buf[0]=='D' )
            {
                #ifdef _DEBUG
                __debugbreak();
                #else
                printf("Sorry, step to debugger in debug builds only\n");
                #endif
                return;
            }
            if( buf[0]=='t' || buf[0]=='T' )
            {
                gbl_show_centipawns = !gbl_show_centipawns;
                tracef_count--;
                keep_going = true;
                printf("Toggle score type, from now on %s\n",
                    gbl_show_centipawns? "display centipawns"
                                       : "byte scores 1-255, 128 neutral, 0 is sentinel" );
            }
            const char *txt = buf;
            if( buf[0]=='+' || buf[0]=='-' || (buf[0]=='p'||buf[0]=='P') )
                txt++;
            std::string nbr(txt);
            size_t len = nbr.length();
            if( len>0 && nbr[len-1]=='\n' )
                nbr = nbr.substr(0,len-1);
            unsigned long n = (unsigned long)atoll(nbr.c_str());
            if( n > 0 )
            {
                free_run = true;
                bool verbose = (len>1 && nbr[len-2]=='v');
                suppress_output = !verbose;
                if( buf[0]=='p' || buf[0]=='P' )
                    target_ply = (uint8_t)n;
                else
                {
                    if( buf[0] == '+' )
                        debug_count = tracef_count+n-1;
                    else if( buf[0] == '-' )
                        debug_count = tracef_count-n-1;
                    else
                        debug_count = n;
                    if( debug_count < tracef_count )
                    {
                        restart_test = true;
                        suppress_output = true;
                        printf( "Test will continue until end then restart to simulate going backwards...\n" );
                    }
                }
            }
        }
        #endif
    }
}
#endif

// logf()   - show miscellaneous details
#ifdef DEBUG_KEEP_LOGF
void logf( const char *fmt, ... )
{
    int size = (int)strlen(fmt) * 3;   // guess at size
    std::string str;
    va_list ap;
    for(;;)
    {
        str.resize(size);
        va_start(ap, fmt);
        int n = vsnprintf((char *)str.data(), size, fmt, ap);
        va_end(ap);
        if( n>-1 && n<size )    // are we done yet?
        {
            str.resize(n);
            break;
        }
        if( n > size )  // Needed size returned
            size = n + 1;   // For null char
        else
            size *= 4;      // Guess at a larger size
    }
    printf( "%s", str.c_str() );
}

static std::string score_table_entry[ MAX_DEPTH + ALLOCATION_PADDING ];

void trace_score_updated( uint8_t score_bigger_is_better )
{
    std::string node = show_node();
    score_table_entry[z.NPLY] = node;
    tracef("SCORE updated, score_bigger_is_better=%s\n", score_txt(score_bigger_is_better).c_str() );
}

void trace_alpha_beta( uint8_t score_smaller_is_better, uint8_t table_bigger_is_better )
{
    if( z.NPLY == 1 )
        tracef( "Alpha-beta dummy check, never cuts off at ply 1\n" );
    else
    {
        std::string node = show_node();
        size_t offset = node.find_last_of(' ');
        if( offset != std::string::npos )
            node = node.substr(0,offset);
        bool cutoff = (score_smaller_is_better<=table_bigger_is_better);
        const char *previous_moves = node.c_str();
        const char *refutes = cutoff?"refutes":"does not refute";
        const char *yes_no  = cutoff?"YES":"NO";
        const char *above   = z.SCORE[z.NPLY-1]==0 ? "NO MOVE YET" : score_table_entry[z.NPLY-1].c_str();
        if( !cutoff && z.SCORE[z.NPLY-1] == 0 )
        {
            tracef( "%s %s by Alpha-beta cutoff, no alternative to %s yet\n",
                        refutes, previous_moves, previous_moves );
        }
        else
        {
            tracef( "%s %s Alpha-beta cutoff, score_smaller_is_better<=ply above: %s (score_smaller_is_better=%s, %s is ply above=%s)\n",
                refutes, previous_moves, yes_no, score_txt(score_smaller_is_better).c_str(), above, score_txt(table_bigger_is_better).c_str() );
        }
    }
}

#endif

static std::string show_node()
{
    std::string s;
    thc::ChessRules cr(start_position);
    thc::Move mv;
    int idx=1;
    while( idx <= z.NPLY )
    {
        ML *ml = z.PLYIX[idx].link_ptr;
        std::string terse = sargon_export_move(ml);
        bool illegal_move = !mv.TerseIn( &cr, terse.c_str() );
        if( idx > 1 )
            s += ' ';
        if( illegal_move )
        {
            s += util::sprintf( "(%s)", terse.c_str() );
            break;
        }
        else
        {
            std::string txt = mv.NaturalOut(&cr);
            s += util::sprintf( "%s", txt.c_str() );
            cr.PlayMove(mv);
            idx++;
        }
    }
    return s;
}

std::string to_algebraic( int sq )
{
    char file = 'a' + sq%10-1;  // 21->a1, 28->h1, 91->a8, 98->h8
    char rank = '1' + sq/10-2;
    std::string ret;
    ret += file;
    ret += rank;
    return ret;
}

std::string score_txt( int val )
{
    if( gbl_show_centipawns )
        return val==0 ? "-" : util::sprintf( "%.1f", (val-128)/8.0 );            
    else
        return util::sprintf( "%u", val );            
}

std::string show_ply_chains( bool show_score )
{
    std::string s;
    thc::ChessRules cr(start_position);
    thc::Move mv;
    for( int idx=1; idx<=z.NPLY; idx++ )
    {
        s += util::sprintf( "%d%s: [%s] ", idx, idx<z.PLYMAX? "" :"u", score_txt(z.SCORE[idx]).c_str() );

        // All moves for this ply are in adjacent memory, with boundaries
        //  of this section of memory stored in array PLYIX_nxt[]
        ML *ml = z.PLYIX_nxt[idx-1];
        ML *ml_nxt = idx<z.NPLY ? z.PLYIX_nxt[idx] : z.MLNXT;

        // An O(N^2) algorithm to find the move with the longest chain of ptrs
        //  starting at that move. If the ply has been sorted, then that is 
        //  the best (static eval) score in this ply, and all moves in the ply
        //  will be in the chain of pointers starting at that move.
        // If the ply hasn't been sorted, then the first move will have the
        //  longest list (and the list will be equivalent to incrementing through
        //  adjacent moves in memory)
        int longest_so_far = 0;
        ML *ml_longest_so_far = ml;
        while( ml < ml_nxt )
        {
            int len = 0;
            for( ML *ml_rover = ml; ml_rover; ml_rover=ml_rover->link_ptr )
                len++;
            if( len >= longest_so_far )
            {
                longest_so_far = len;
                ml_longest_so_far = ml;
            }
            bool double_move = IS_DOUBLE_MOVE(ml->flags);
            ml++;
            if( double_move )
                ml++;
        }

        // Show the moves in linked list order
        ml = ml_longest_so_far;
        while( ml )
        {
            s += ' ';

            // One move in the chain is the current move we are evaluating
            //  at in this ply
            bool gap=false;
            bool need_arrow=false;
            if( ml == z.BESTM )
            {
                s += "BESTM";
                gap = true;
                need_arrow=true;
            }
            if( ml == z.MLPTRJ )
            {
                if( gap )
                    s += " ";
                s += "MLPTRJ";
                need_arrow=true;
            }
            if( ml == z.PLYIX[idx].link_ptr )
            {
                need_arrow=true;
            }
            if( need_arrow )
            {
                s += "->";
            }
            std::string terse = sargon_export_move(ml);
            bool illegal_move = !mv.TerseIn( &cr, terse.c_str() );
            std::string txt = mv.NaturalOut(&cr);
            const char *mv_txt = txt.c_str();
            if( illegal_move )
                s += util::sprintf( "(%s)", terse.c_str() );
            else
            {
                std::string txt = mv.NaturalOut(&cr);
                const char *mv_txt = txt.c_str();
                s += util::sprintf( "%s", mv_txt );
            }

            // Show the score as well
            bool show = show_score && !illegal_move;
            if( show )
            {
                s += '(';
                s += score_txt(ml->val);
                s += ')';
            }
            ml = ml->link_ptr;
        }
        s += "\n";
        ml = z.PLYIX[idx].link_ptr;
        std::string terse = sargon_export_move(ml);
        bool ok = mv.TerseIn( &cr, terse.c_str() );
        if( ok )
            cr.PlayMove(mv);
        else
        {
            printf( "%s illegal\n", terse.c_str() );
            break;
        }
    }
    return s;
}

#ifdef DEBUG_FUNC_CALLBACKS
//
// Stub execution modifiers
// ========================
//

// Only DEBUG_WIKIPEDIA_EXECUTION needs to alter GENMOV() execution
#ifndef DEBUG_WIKIPEDIA_EXECUTION
void callback_genmov()
{
}
#endif

// Only DEBUG_WIKIPEDIA_EXECUTION needs to alter POINTS() execution
#ifndef DEBUG_WIKIPEDIA_EXECUTION
uint8_t callback_points( bool &early_exit )
{
    early_exit=false;
    return 0;
}
#endif

// Both DEBUG_WIKIPEDIA_EXECUTION and DEBUG_GUIDED_EXECUTION alter ADMOVE()
#ifdef DEBUG_NORMAL_EXECUTION
void callback_admove( bool &early_exit )
{
    early_exit=false;
}
#endif
#endif


#ifdef DEBUG_GUIDED_EXECUTION
//
// Guided Execution
// ================
//
// For a while we used guided (allow a subset of moves to reduce
// noise) tests to help us understand Sargon internals. I'm reluctant
// to throw these tests away.

// For DEBUG_GUIDED_EXECUTION alter ADMOVE(), by restricting generated moves
void callback_admove( bool &early_exit )
{
    early_exit=true;

    // Guided move, early exit UNLESS we find pending move in
    //  guided move list
    thc::Square from, to;
    sargon_export_square(z.M1,from);
    sargon_export_square(z.M2,to);
    int ply = 1;
    for( const std::string s: guide_moves )
    {
        if( ply == z.NPLY )
        {
            size_t len = s.length();
            for( size_t offset=0; offset+4 <= len; offset+=5 )
            {
                std::string terse = s.substr(offset,4);
                if( terse == "****" )
                {
                    early_exit = false;
                    return;
                }
                thc::Square src = thc::make_square( terse[0], terse[1] );
                thc::Square dst = thc::make_square( terse[2], terse[3] );
                if( from==src && to==dst )
                {
                    early_exit = false;
                    return;
                }
            }
        }
        ply++;
    }
}
#endif


#ifdef DEBUG_WIKIPEDIA_EXECUTION
//
// Wikipedia Alpha-Beta pruning example
// ====================================
//
// We now have analysed Alpha-Beta to death and it doesn't confuse me as it once did
// So consider getting rid of this for simplicity's sake. For the moment I am reluctant
// to delete all the work involved!
// 
// From https://en.wikipedia.org/wiki/Alpha%E2%80%93beta_pruning
//
//  ### indicates pruned branches
// 
//                             SCORE                                        MOVE ORDER
// 
// 0 MAX->                       6                                                
//                             _/|\_                                           _/|\_
//                         ___/  |  \___                                   ___/  |  \___    
//                    ____/      |      \____                         ____/      |      \____
//                   /           |           \                       /           |           \
// 1 MIN->          3			 6		      5                     0			 1		      2            
//                 / \           |\          /#                    / \           |\          /#
//                /   \          | \        / #                   /   \          | \        / #
// 2 MAX->       5     3         6  7      5  8                  3     4        14 15     23 24            
//              / \     \       / \  \     |  ##                / \     \       / \  \     |  ##
//             /   \     \     /   \  \    |  # #              /   \     \     /   \  \    |  # #
// 3 MIN->    5     4     3   6     6  7   5  8  6            5     6    12  16    17 21  25  x  x         
//           /|    /|#    |   |    /#  |   |  ##  #          /|    /|#    |   |    /#  |   |  ##  #
//          / |   / | #   |   |   / #  |   |  # #  #        / |   / | #   |   |   / #  |   |  # #  #
// 4       5  6  7  4  5  3   6  6  9  7   5  9  8  6      7  8  9 10 11 13  18 19 20 22  26  x  x  x      


const char *wikipedia_tree[] =
{
    "1 365",     // 0,1,2
    "2 53",      // 3,4
    "3 54",      // 5,6    
    "4 56",      // 7,8 
    "4 74@5",    // 9,10,11  
    "3 3",       // 12   
    "4 3",       // 13   
    "2 67",      // 14,15  
    "3 66",      // 16,17  
    "4 6",       // 18   
    "4 6@9",     // 19,20   
    "3 7",       // 21   
    "4 7",       // 22   
    "2 58",      // 23,24  
    "3 5",       // 25   
    "4 5",       // 26   
    "@ 86",      //        
    "@ 98",      //         
    "@ 6"        //       
};

static int wikipedia_nbr_strings = sizeof(wikipedia_tree)/sizeof(wikipedia_tree[0]);
static int wikipedia_string_nbr    = 0;
static int wikipedia_string_offset = 2;

// For DEBUG_WIKIPEDIA_EXECUTION alter GENMOV(), to make WIKIPEDIA example operate
void callback_genmov()
{
    static int nbr_calls;
    thc::ChessPosition cp;
    sargon_export_position(cp);
    std::string s = cp.ToDebugStr();
    ++nbr_calls;
    //printf( "GENMOV() call %d, NPLY=%d%s\n", nbr_calls, z.NPLY, s.c_str() );
    bool in_range = wikipedia_string_nbr < wikipedia_nbr_strings;
    uint8_t nply= z.NPLY+1;
    const char *guide = in_range ? wikipedia_tree[wikipedia_string_nbr] : 0;
    if( guide && *guide == ('0'+nply) )
    {
        const char *t = guide+2;
        int nbr_pruned=0;
        while( *t )
        {
            if( *t++ == '@' )
                nbr_pruned++;
        }
        admove_count = 0;
        admove_limit = (int)strlen(guide+2) - nbr_pruned;     // eg "74@5" -> 3. '5' is pruned but the move must be generated
        if( nply < 4 )
            wikipedia_string_nbr++;
        //printf( "GENMOV() %d moves please!\n", admove_limit );
    }
    else
    {
        printf( "ERROR: GENMOV() tree wikipedia_string_nbr=%d\n",  wikipedia_string_nbr );
        if( guide )
            printf( "*guide=%c z.NPLY=%d\n", *guide, z.NPLY );
        exit(0);
    }
}

// For DEBUG_WIKIPEDIA_EXECUTION alter POINTS(), to make WIKIPEDIA example operate
uint8_t callback_points( bool &early_exit )
{
    early_exit = false;
    if( z.NPLY == 0 )   // single call to POINTS() at ply 0
        return 0;   // Normal processing
    early_exit = true;
    uint8_t ret_val=0;
    static int nbr_calls;
    thc::ChessPosition cp;
    sargon_export_position(cp);
    std::string s = cp.ToDebugStr();
    ++nbr_calls;
    // printf( "POINTS() call %d, NPLY=%d%s\n", nbr_calls, z.NPLY, s.c_str() );
    bool in_range = wikipedia_string_nbr < wikipedia_nbr_strings;
    const char *guide = in_range ? wikipedia_tree[wikipedia_string_nbr] : 0;
    if( z.NPLY < 4 )
    {
        int score = 0;
        unsigned int val = sargon_import_value( 1.0 * score );
        ret_val = (uint8_t)val;
        // printf( "POINTS() injected placeholder %d,%f\n", val, score*1.0 );
    }
    else if( guide && *guide=='4' && wikipedia_string_offset < strlen(guide) )
    {
        int score = *(guide  + wikipedia_string_offset++) - '0';
        score = 0-score;
        unsigned int val = sargon_import_value( 1.0 * score );
        ret_val = (uint8_t)val;
        if( *(guide  + wikipedia_string_offset) == '@' )
            wikipedia_string_offset += 2;   // skip over a pruned move
        if( *(guide  + wikipedia_string_offset) == '\0' )
        {
            wikipedia_string_offset=2;
            wikipedia_string_nbr++;
        }
        // printf( "POINTS() injected %d,%f\n", val, score*1.0 );
    }
    else
    {
        printf( "ERROR: POINTS() tree wikipedia_string_nbr=%d\n",  wikipedia_string_nbr );
        if( wikipedia_string_nbr < wikipedia_nbr_strings )
            printf( "*wikipedia_tree[wikipedia_string_nbr]=%s wikipedia_string_offset=%d\n", wikipedia_tree[wikipedia_string_nbr], wikipedia_string_offset );
        exit(0);
    }
    return ret_val;
}

// For DEBUG_WIKIPEDIA_EXECUTION alter ADMOVE(), to make WIKIPEDIA example operate
void callback_admove( bool &early_exit )
{
    early_exit=true;

    // Wikipedia example limit number of moves
    if( admove_count < admove_limit )
    {
        admove_count++;
        early_exit = false;
    }
}

/*

   Complete trace
   --------------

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
 4       5  6  7  4  5  3   6  6  9  7   5  9  8  6     a5 b6 a5 b6 b5 a6  a5 a5 b6 a6  a5  a6 b6 a6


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

Best move = b1c3

All tests passed. Elapsed time = 0.010 seconds

*/

#endif

