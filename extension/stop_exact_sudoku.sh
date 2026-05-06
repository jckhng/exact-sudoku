#!/bin/sh
pkill -f '/exact-sudoku/bin/armhf/exact-sudoku' 2>/dev/null || pkill -f 'exact-sudoku' 2>/dev/null || true
