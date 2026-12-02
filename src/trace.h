//
//  Was bridge.h (testing Bridge between Sargon-x86 and Zargon)
//  Now trace.h (trace and debug facilities for Zargon)
//
#ifndef TRACE_H_INCLUDED
#define TRACE_H_INCLUDED
#include <string>
#include "thc.h"

// Some different use/testing scenarios (pick one only)
#define SCENARIO_PRODUCTION
//#define SCENARIO_BASIC_DEBUGGING
//#define SCENARIO_SINGLE_STEPPING

// Most testing doesn't need special conditional compilation, but
//  we do have the following (pick zero or more, but only one of
//  DEBUG_GUIDED_EXECUTION and DEBUG_WIKIPEDIA_EXECUTION)
//#define DEBUG_FUNC_LOG                // Log Sargon function entry and exit
//#define DEBUG_GUIDED_EXECUTION        // Guided examples with limited number of moves
//#define DEBUG_WIKIPEDIA_EXECUTION     // Wikipedia alpha-beta example

// Determine whether execution is altered
#define DEBUG_NORMAL_EXECUTION          // Unaltered Sargon core
#ifdef DEBUG_WIKIPEDIA_EXECUTION        // Alter scoring and move generation
    #undef DEBUG_NORMAL_EXECUTION
#endif
#ifdef DEBUG_GUIDED_EXECUTION           // Alter move generation
    #undef DEBUG_NORMAL_EXECUTION
#endif

// All of the special testing conditionals require function callbacks
#ifdef DEBUG_FUNC_LOG
    #define DEBUG_FUNC_CALLBACKS
#endif
#ifdef DEBUG_WIKIPEDIA_EXECUTION
    #define DEBUG_FUNC_CALLBACKS
#endif
#ifdef DEBUG_GUIDED_EXECUTION
    #define DEBUG_FUNC_CALLBACKS
#endif

// Production, eliminate all overheads
#ifdef SCENARIO_PRODUCTION
#endif

// Debugging, show the essentials
#ifdef SCENARIO_BASIC_DEBUGGING
#define DEBUG_KEEP_TRACEF
#define DEBUG_KEEP_LOGF
#endif

// Debugging with single stepping
#ifdef SCENARIO_SINGLE_STEPPING
#define DEBUG_KEEP_TRACEF
#define DEBUG_KEEP_LOGF
#define DEBUG_SINGLE_STEP
#endif

// True if main_tests() running, false if main_uci() running
extern bool zargon_tests;

// True if minimax and documentation tests
// False if UCI or performance tests
//  so false if maximum performance required,
extern bool zargon_executable_documentation;

// Individual callback functions
void callback_ldar( uint8_t &out_random_number );
void callback_yes_best_move();
void callback_after_points( uint8_t &points );
void callback_test_alpha_beta_cutoff( uint8_t score_smaller_is_better, const uint8_t *p );
void callback_is_this_best_move( uint8_t score_bigger_is_better, const uint8_t *p );

// UCI needs only a small subset of the callbacks
void callback_uci_after_points();

// Sargon functions enumeration
enum FUNC_ENUM
{
    FE_null,
    FE_PATH,
    FE_MPIECE,
    FE_ENPSNT,
    FE_ADJPTR,
    FE_CASTLE,
    FE_ADMOVE,
    FE_GENMOV,
    FE_ATTACK,
    FE_ATKSAV,
    FE_PNCK,
    FE_PINFND,
    FE_XCHNG,
    FE_NEXTAD,
    FE_POINTS,
    FE_MOVE,
    FE_UNMOVE,
    FE_SORTM,
    FE_EVAL,
    FE_FNDMOV,
    FE_ASCEND
};

// tracef() - show progress of chess algorithm
#ifdef DEBUG_KEEP_TRACEF
void tracef( const char *fmt, ... );
void trace_score_updated( uint8_t score_bigger_is_better );
void trace_alpha_beta( uint8_t score_smaller_is_better, uint8_t table_bigger_is_better );
#else
#define tracef(format, ...) (void)0
#define trace_score_updated( score_bigger_is_better ) (void)0
#define trace_alpha_beta( score_smaller_is_better, table_bigger_is_better ) (void)0
#endif

// logf()   - show miscellaneous details
#ifdef DEBUG_KEEP_LOGF
void logf( const char *fmt, ... );
#else
#define logf(format, ...) (void)0
#endif

// Use an automatic (stack) instance of this to capture entry and exit from Sargon
//  functions (using constructor and destructor respectively)
#ifdef DEBUG_FUNC_CALLBACKS
class function_in_out
{
    FUNC_ENUM saved_fe;
public:
    bool    early_exit;
    uint8_t ret_val;
    function_in_out( FUNC_ENUM fe );
    ~function_in_out();
    void log( FUNC_ENUM fe, bool in, bool insist );
};
#endif

//  Optionally include Zargon function callbacks for
//   guided tests and logging
#ifdef DEBUG_FUNC_CALLBACKS
#define trace_func(fe)                function_in_out temp_fio(fe)
#define trace_func_return_void(fe)    function_in_out temp_fio(fe);  if(temp_fio.early_exit) return
#define trace_func_return_uint8_t(fe) function_in_out temp_fio(fe);  if(temp_fio.early_exit) return temp_fio.ret_val
#else
#define trace_func(fe)
#define trace_func_return_void(fe)
#define trace_func_return_uint8_t(fe)
#endif

// For guided tests
void callback_guide_moves_register( std::string guide );
void callback_guide_moves_clear();

// Misc diagnostics
void callback_start_position_register( const thc::ChessPosition &cp );
bool callback_restart_test();

// Very useful tracing function!
std::string show_ply_chains( bool show_score=false );
std::string score_txt(int val);

#endif  // TRACE_H_INCLUDED
