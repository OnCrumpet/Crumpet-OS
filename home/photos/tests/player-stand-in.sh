#!/bin/sh
# Stands in for crumpet-photos-open: says what it was asked for, and then how the film went.
printf '%s\n' "$@" > "$2"
echo "at 0 90000"
echo shown
echo "at 10000 90000"
echo "at 12345 90000"
echo next
