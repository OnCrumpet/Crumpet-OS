#!/usr/bin/python3
"""type-pin.py PIN COMMAND...   runs COMMAND in a terminal and types PIN when it asks for it.
For tests: it stands in for whoever sits at the device. Put inside by test-updates.sh."""
import os, pty, sys, time

typed = False


def answer(fd):
    global typed
    data = os.read(fd, 1000)
    if b"assword" in data and not typed:
        typed = True
        time.sleep(40)  # As someone with a remote may take.
        os.write(fd, sys.argv[1].encode() + b"\n")
    return data


sys.exit(os.waitstatus_to_exitcode(pty.spawn(sys.argv[2:], answer)))
