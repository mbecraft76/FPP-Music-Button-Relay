#!/bin/sh

# fppd loads libfpp-plugin-RelayButton.so once at its own startup.
# scripts/fpp_install.sh - plus FPP's own core-upgrade pass, which rebuilds
# every plugin that has a Makefile - is what produces it. Only rebuild here
# when the library is actually missing, since this hook runs on every fppd
# start/stop and an unconditional 'make' would delay that for no benefit.

BASEDIR=$(dirname $0)
cd $BASEDIR
cd ..

if [ ! -f libfpp-plugin-RelayButton.so ]; then
    echo "Running fpp-plugin-RelayButton PreStart Script - libfpp-plugin-RelayButton.so is missing, rebuilding"
    make "SRCDIR=${SRCDIR}"
fi
