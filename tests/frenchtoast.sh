#!/bin/bash
# The same drawing in ngspice, for test_frenchtoast.cpp: writes <dir>/toast_<octave>_<mV>.txt (time, volts), the last 50 ms of a 220 Hz note, LEVEL 10, DIST 7, EQ 5
d=${1:-.}; mkdir -p "$d"
one() { local o=$1 mv=$2 f=$d/toast_$1_$2; cat > $f.cir <<C
* French Toast
V1 v 0 9
VI src 0 SIN(0 ${mv}m 220)
RG src in 10k
C1 in b1 0.1u
R1 v c1 47k
R2 e1 0 1k
Q1 c1 b1 e1 n
R3 v c2 4.7k
R4 e2 0 4.7k
Q2 c2 c1 e2 n
C2 b1 e2 1n
R5 e2 m 100k
R6 m 0 100k
C3 m 0 0.1u
R7 m b1 47k
C4 c2 h1 10u
R8 h1 0 100k
C5 e2 h2 10u
R9 h2 0 100k
R10 v o 100k
D1 o h1 g
R11 o d $([ $o = 1 ] && echo 1 || echo 10G)
D2 d h2 g
C6 o p 10u
R12 p w 15.001k
R13 w q 35.001k
R14 q 0 220
C7 w b3 10u
R15 v b3 150k
R16 b3 0 15k
R17 v c3 10k
R18 e3 0 1k
C8 e3 0 10u
Q3 c3 b3 e3 n
C9 c3 a 10u
D3 a 0 g
D4 0 a g
C10 a t 3.3n
R19 a l 22k
C11 l 0 47n
R20 l u 4.7k
R21 t x 25.001k
R22 x u 25.001k
C12 x b4 10u
R23 v b4 470k
R24 b4 0 47k
R25 v c4 10k
R26 e4 0 1.5k
Q4 c4 b4 e4 n
C13 c4 y 10u
R27 y out 1
R28 out 0 50.001k
R29 out 0 1meg
C14 out 0 500p
.model n NPN(IS=1e-14 BF=300 BR=4)
.model g D(IS=2e-7 N=1.3)
.options temp=26.84 tnom=26.84 reltol=1e-5
.control
tran 5u 3.05 3 5u
set wr_singlescale
wrdata $f.txt v(out)
quit
.endc
.end
C
ngspice -b $f.cir > $f.log 2>&1; }
for o in 0 1; do for mv in 2 20 200; do one $o $mv & done; done; wait
