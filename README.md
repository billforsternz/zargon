What is this?
=============

The book "Sargon, a computer chess program", by Dan and Kathe Spracklen
published by Hayden in 1978 presents the source code to the classic
early chess program Sargon in Z80 assembly language. This is my *SECOND* project
to bring the code presented in the book back to life in the modern era.

My First Sargon Project
=======================

One of my Covid years projects was [my first Sargon project](https://github.com/billforsternz/retro-sargon).
This was a significant effort and was pretty successful, but I have now taken
things to a whole new level...

AI Statement
============

I might be the only programmer working on old games and retro projects who has
yet to discover AI. As I write these words on December 2nd 2026, I have not used
AI at all for either of my Sargon projects. Probably a mistake, I could presumably
have made much faster progress if I had!

Zargon
======

For my first Sargon 1978 project I translated the original Sargon Z80 assembly to x86 assembly.
This was pretty successful, and ultimately produced a fun, fully working Sargon 1978 UCI engine
for Windows.

For this project I decided I could go further with a different approach. This time
I translated the Sargon Z80 assembly to C (actually C++, but it's mostly the C
subset of C++). To try and avoid confusion and to cleanly separate this from my
first Sargon project (let's call that one Sargon-x86) this 100% C/C++ Sargon project
is called Zargon instead.

There are several motivations behind Zargon;
- 32 bit x86 assembly is a dead end. Even 64 bit x64 bit is increasingly looking like
a second class citizen in an ARM dominated world. By using C I can make Sargon 1978
available to anybody who's interested on any computer.
- I was fascinated by the Spracklen's code, but I still did't *really* understand
it until I had translated it completely to idiomatic C/C++ code and pulled it apart
and fully instrumented it with Zargon.
- Paradoxically it's faster. Although assembler -> assembler sounds like the route to
ultimate performance, the x86 assembler from my first project was undeniably a bit
clunky. The Intel processors it runs on have millions of transistors, and the code
I asked them to run was kind of like getting them to run like a speeded up 1970s
CPU with thousands of transistors. A C version plus a modern compiler removes the
handcuffs and lets Sargon fly. Initially when I got Zargon to work it was simply a
line by line translation, and it was slower than Sargon-x86, as I expected. But not
that much slower. And rewriting a few functions in the hot path (PATH, ATTACK,
ATKSAV, PNCK) has got Zargon running twice as fast as Sargon-x86. Completing Zargon
by translating every Sargon function to idiomatic C++ has got Zargon running three
times as fast as Sargon.
- *Future?*. Maybe it can be *much* faster. I don't know much about modern engine programming.
But I do know that they use transposition tables and that this technique alone can
speed them by orders of magnitude. Ultimately I hope to bring tranposition tables
to Zargon and generate the exact same moves as Sargon-x86 millions of times faster
than the original rather than just tens of thousands of times faster. It's possible
I'm a fool. (For now I briefly tried experiments along this line with only very limited success).
- *Future?*. Maybe with all other goals met it might be interesting to try and make a stronger
version of the engine.

Current Status
==============

I have spent a long time polishing this project and bringing it up to what I consider
to be a publishable standard, fit to sit alongside Sargon-x86.  I am confident it's
now fully ready. It does everything Sargon-x86 did and more, and it's much much
faster. By getting rid of the reliance on 32 bit x86 assembly language it's a much
more accessible project for further tinkering by other hobbyists.

There is now (at least one) Github release available right here, and you can download
Zargon in Windows .exe form and start playing with it immediately. Not only is it a
UCI chess engine that should work in any chess GUI, it has a workable console interface
so you can play chess with it standalone, something like the original Sargon interface
from 1978, with a few modern refinements (like proper SAN chess notation, and the ability
to save games).

Zargon runs exactly the same algorithm as Sargon, generating exactly the same moves,
but even faster than before (3 times faster than Sargon-x86). Actually there is one
exception to that, during the translation to C++ process I found and fixed a fairly
significant bug in the original Z80 Sargon code. I have tagged this bug with the
text ATKSAV_BUG if you are interested in investigating within the Git history. I
will write more about this in the future.

Development Process
===================

I started out by building a kind of Z80 virtual machine in C and translating the
Sargon Z80 code line by line to run in that context. I was able to verify and debug
it by keeping it in strict binary byte by byte sync with Sargon-x86. Once I had all
the Sargon code running on the Z80 virtual machine, I started translating to idiomatic
C++, function by function (I retained the original Sargon function names). Eventually
I was able to throw off the shackles of the virtual machine and work in normal C++
with no trace of Z80 artifacts. At that point I developed a trace and debug facility
that let me single step through the key steps of the chess algorithm and finally
understand exactly how Sargon works. I've documented my new understanding extensively
at the bottom of src/zargon.hpp. By the way, if you take a look at that file you might
immediately notice its family resemblence to the original Sargon source code.

Sometimes I talk about C++ and sometimes about C. Strictly speaking I am using C++
although I use a small subset of that very big language, basically C plus some
ergonomic quality of life improvements. Very late in the process I decided to
merge zargon.cpp (very C like) and zargon.h into a single zargon.hpp. This actually
makes the family resemblance to the original Sargon source code greater, data and
code all in one place. It makes it harder for me to argue the code is basically C
rather than C++ though, as the code now manifests as inline methods of a Zargon class!

In the first, provisional, version of this README I reproduced a paragraph of source
code to show the first stage of conversion to C++. I will retain it here because it
is interesting I think, although the Zargon code looks nothing like that now;

This is an early extract from zargon.cpp (now zargon.hpp), it includes numbered lines
from the original Z80 code on the right as comments. I hand converted it to statements
that C can deal with given a bunch of suitable macros. Please feel free to dig into the code for more information.
The [Commit history](https://github.com/billforsternz/zargon/commits/main/) might also
be of interest.

<pre><code><br>
//***********************************************************              //0821: ;***********************************************************
// GENERATE MOVE ROUTINE                                                   //0822: ; GENERATE MOVE ROUTINE
//***********************************************************              //0823: ;***********************************************************
// FUNCTION:  --  To generate the move set for all of the                  //0824: ; FUNCTION:  --  To generate the move set for all of the
//                pieces of a given color.                                 //0825: ;                pieces of a given color.
//                                                                         //0826: ;
// CALLED BY: --  FNDMOV                                                   //0827: ; CALLED BY: --  FNDMOV
//                                                                         //0828: ;
// CALLS:     --  MPIECE                                                   //0829: ; CALLS:     --  MPIECE
//                INCHK                                                    //0830: ;                INCHK
//                                                                         //0831: ;
// ARGUMENTS: --  None                                                     //0832: ; ARGUMENTS: --  None
//***********************************************************              //0833: ;***********************************************************
void GENMOV() {
        callback_zargon_bridge(CB_GENMOV);
        CALLu   (INCHK);                //  Test for King in check         //0834: GENMOV: CALL    INCHK           ; Test for King in check
        LD      (val(CKFLG),a);         //  Save attack count as flag      //0835:         LD      (CKFLG),a       ; Save attack count as flag
        LD      (de,v16(MLNXT));        //  Addr of next avail list space  //0836:         LD      de,(MLNXT)      ; Addr of next avail list space
        LD      (hl,v16(MLPTRI));       //  Ply list pointer index         //0837:         LD      hl,(MLPTRI)     ; Ply list pointer index
        INC16   (hl);                   //  Increment to next ply          //0838:         INC     hl              ; Increment to next ply
        INC16   (hl);                                                      //0839:         INC     hl
        LD      (ptr(hl),e);            //  Save move list pointer         //0840:         LD      (hl),e          ; Save move list pointer
        INC16   (hl);                                                      //0841:         INC     hl
        LD      (ptr(hl),d);                                               //0842:         LD      (hl),d
        INC16   (hl);                                                      //0843:         INC     hl
        LD      (v16(MLPTRI),hl);       //  Save new index                 //0844:         LD      (MLPTRI),hl     ; Save new index
        LD      (v16(MLLST),hl);        //  Last pointer for chain init.   //0845:         LD      (MLLST),hl      ; Last pointer for chain init.
        LD      (a,21);                 //  First position on board        //0846:         LD      a,21            ; First position on board
GM5:    LD      (val(M1),a);            //  Save as index                  //0847: GM5:    LD      (M1),a          ; Save as index
        LD      (ix,v16(M1));           //  Load board index               //0848:         LD      ix,(M1)         ; Load board index
        LD      (a,ptr(ix+BOARD));      //  Fetch board contents           //0849:         LD      a,(ix+BOARD)    ; Fetch board contents
        AND     (a);                    //  Is it empty ?                  //0850:         AND     a               ; Is it empty ?
        JR      (Z,GM10);               //  Yes - Jump                     //0851:         JR      Z,GM10          ; Yes - Jump
        CP      (-1);                   //  Is it a border square ?        //0852:         CP      -1              ; Is it a border square ?
        JR      (Z,GM10);               //  Yes - Jump                     //0853:         JR      Z,GM10          ; Yes - Jump
        LD      (val(P1),a);            //  Save piece                     //0854:         LD      (P1),a          ; Save piece
        LD      (hl,addr(COLOR));       //  Address of color of piece      //0855:         LD      hl,COLOR        ; Address of color of piece
        XOR     (ptr(hl));              //  Test color of piece            //0856:         XOR     (hl)            ; Test color of piece
        BIT     (7,a);                  //  Match ?                        //0857:         BIT     7,a             ; Match ?
        CALL    (Z,MPIECE);             //  Yes - call Move Piece          //0858:         CALL    Z,MPIECE        ; Yes - call Move Piece
GM10:   LD      (a,val(M1));            //  Fetch current board position   //0859: GM10:   LD      a,(M1)          ; Fetch current board position
        INC     (a);                    //  Incr to next board position    //0860:         INC     a               ; Incr to next board position
        CP      (99);                   //  End of board array ?           //0861:         CP      99              ; End of board array ?
        JP      (NZ,GM5);               //  No - Jump                      //0862:         JP      NZ,GM5          ; No - Jump
        RETu;                           //  Return                         //0863:         RET                     ; Return
}                                                                          //0864:
</code></pre>

Compatibility with Sargon-x86
=============================

Zargon is very much compatible with my earlier Sargon-x86 project. The scaffolding
around the Spracklen's inner core is retained (and enhanced) to provide test
harnesses and a UCI engine. A console interface for standalone operation is new. I have
used the same test suite I used to get Sargon-x86 running, although this time I
have merged everything into one executable rather than having separate UCI engine
and test parts.

How to Use Zargon
=================

Windows users can download the .exe from the github release page and they're ready
to go. Run it from the command line with -? to see how to run tests. Probably more
to the point is running it as a UCI engine within a chess GUI or running with
no command line options to run the console. Enter moves with SAN notation, or
enter a FEN chess position then the 'go' command starts a game. There is a menu
of other useful commands, I like 'big' to improve the graphics (you need to be able
to grow your console to 50 x 132 or so).

Non Windows users will need to build from source. I'm sorry I don't have a build
procedure in place for you (there is a Windows Visual Studio 2022 project file
for Windows developers), but simply grabbing the src directory and compiling
all the .cpp files (except zargon.cpp, obsolete in the presence of zargon.hpp)
with g++ should work. Something like;

g++ main.cpp sargon-engine.cpp sargon-interface.cpp sargon-minimax.cpp sargon-pv.cpp sargon-tests.cpp thc.cpp trace.cpp util.cpp

Acknowledgment of Original Authorship
=====================================

I am very happy to report that on 17th December 2026 I received written
permission from Kathleen and Dan Spracklen to reproduce their Sargon
code in my projects.

When I first started work on Sargon I tried and failed to make contact with
the Spracklens to ask for permission. Thanks to John Calhoun for helping make
contact now. The following paragraph was my original statement on program ownership,
before I received permission from the Spracklens;

I acknowledge the ownership of legendary programmers Dan and Kathe
Spracklen. When I started on my first Sargon project I added that if they contact me
in respect of this project, I will honour their wishes, whatever they
may be. Since then though I have put a huge amount of effort into
polishing this into a model project. I've opened up a window into the
program, and brought it back to life. I think I would have a great deal
of difficulty deleting this project now, if I was asked to do that.
Hopefully a purely hypothetical question. There is clearly no commercial
motive of incentive for anyone in this project. As I wrote on Twitter "I
am porting a 70s chess program written in Z80 assembly to run on modern
machines with a standard chess engine interface. Never has a project
been more guaranteed not to generate a single cent of revenue."
