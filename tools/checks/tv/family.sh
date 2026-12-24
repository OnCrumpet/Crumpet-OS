# No PIN was chosen on this device, so no child can be added: only that the service is there, and
# for whom.
profiles() { person crumpet-os-family status | tee /dev/stderr | grep -q '"who": "grown"'; }
check "the children's profiles answer" profiles
no_child() { person python3 -c 'import socket; s = socket.socket(socket.AF_UNIX); s.connect("/run/crumpet-os-family"); s.sendall(b"{\"do\": \"save\", \"child\": {}}\n"); print(s.makefile().readline())' | tee /dev/stderr | grep -q '"error": "Children need a device with a PIN."'; }
check "and take no child that could not be kept in" no_child
others_out() { ! runuser -u nobody -- crumpet-os-family status; }
check "nobody but who is signed in gets there" others_out
