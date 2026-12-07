/****************************************************************************
 * This project is a Windows port of the classic program Sargon, as
 * presented in the book "Sargon a Z80 Computer Chess Program" by Dan
 * and Kathe Spracklen (Hayden Books 1978).
 *
 * File: main.h
 *       main() entry point and dispatch to either tests or UCI engine
 *
 * Bill Forster, https://github.com/billforsternz/retro-sargon
 ****************************************************************************/

#ifndef MAIN_H_INCLUDED
#define MAIN_H_INCLUDED
#include <stdint.h>
#include "zargon.hpp"
#include "trace.h"

extern Zargon gbl_zargon;
extern int main( int argc, const char *argv[] );
extern int main_uci( int argc, const char *argv[] );
extern int main_tests( int argc, const char *argv[] );

#endif MAIN_H_INCLUDED
