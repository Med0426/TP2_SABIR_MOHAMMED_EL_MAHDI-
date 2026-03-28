CC      = gcc
CFLAGS  = -Wall -Werror
LDFLAGS = -lreadline

# ------------------------------------------------------------------ #
# Default: build both binaries                                         #
# ------------------------------------------------------------------ #
all: biceps servbeuip

# ------------------------------------------------------------------ #
# biceps  — shell + command manager (gescom) + network library (creme) #
# ------------------------------------------------------------------ #
biceps: biceps.c gescom.c creme.c gescom.h creme.h
	$(CC) $(CFLAGS) -o biceps biceps.c gescom.c creme.c $(LDFLAGS)

# Debug build: enables TRACE printf blocks                            #
biceps-trace: biceps.c gescom.c creme.c gescom.h creme.h
	$(CC) $(CFLAGS) -DTRACE -o biceps-trace biceps.c gescom.c creme.c $(LDFLAGS)

# ------------------------------------------------------------------ #
# servbeuip — BEUIP protocol server                                    #
# ------------------------------------------------------------------ #
servbeuip: servbeuip.c creme.c creme.h
	$(CC) $(CFLAGS) -o servbeuip servbeuip.c creme.c

# Debug build with TRACE output                                       #
servbeuip-trace: servbeuip.c creme.c creme.h
	$(CC) $(CFLAGS) -DTRACE -o servbeuip-trace servbeuip.c creme.c

# ------------------------------------------------------------------ #
# Housekeeping                                                          #
# ------------------------------------------------------------------ #
clean:
	rm -f biceps biceps-trace servbeuip servbeuip-trace

.PHONY: all clean
