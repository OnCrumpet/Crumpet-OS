#!/usr/bin/env python3
"""Starts a Crumpet OS image in a virtual machine (QEMU) and drives it.

vm.py start IMAGE [WIDTH HEIGHT]   a fresh 32 GB disk from IMAGE, then start it
vm.py again [WIDTH HEIGHT]         start the same disk again, with what was saved on it
vm.py sh COMMAND                   run a command inside (an image built with "test" only)
vm.py shot FILE.png                a picture of the screen
vm.py key KEY...                   press keys, by QEMU's names: ret, right, esc, ctrl+c
vm.py tap X Y                      touch the screen there, in percent of its width and height
vm.py reset | quit                 press the reset button | pull the plug

A test image takes its updates from port 8000 on this machine:
    tools/release.sh sign FOLDER && python3 -m http.server 8000 --directory FOLDER

The disk, the sockets and serial.log are kept in $CRUMPET_VM (./vm when that is not set).
$CRUMPET_MEMORY is its memory in MB, and $CRUMPET_QEMU can hold more arguments for QEMU.
$CRUMPET_DISK is the kind of disk, as QEMU names it: nvme,serial=1 or usb-storage or ide-hd.
$CRUMPET_SECURE_BOOT switches Secure Boot on for "start", as on a new PC: "all" trusts both keys that Microsoft
signs with, "uefi11" and "uefi23" only the one of that year (PC only, needs virt-firmware).
Needs QEMU with virtio-vga (Arch's qemu-hw-display-virtio-vga crashes QEMU without
qemu-hw-display-virtio-gpu beside it), and OVMF from the edk2-ovmf package. On an ARM machine it
starts ARM images. Arch Linux ARM has no firmware for that, so it takes the one of Debian and
Ubuntu's package qemu-efi-aarch64.

Without /dev/kvm everything is emulated, which works but is many times slower.
"""
import base64, json, os, platform, shutil, socket, subprocess, sys, time

HERE = os.path.abspath(os.environ.get("CRUMPET_VM", "vm"))
ARM = platform.machine() == "aarch64"
FIRMWARE = "/usr/share/AAVMF" if ARM else "/usr/share/edk2/x64"
CODE, VARS = ("AAVMF_CODE.fd", "AAVMF_VARS.fd") if ARM else ("OVMF_CODE.4m.fd", "OVMF_VARS.4m.fd")
# Firmware that can have Secure Boot is another file, and "again" has to take the same one.
SECURE = "OVMF_CODE.secboot.4m.fd"
KVM = os.path.exists("/dev/kvm")


def at(name):
    return os.path.join(HERE, name)


def connect(name):
    s = socket.socket(socket.AF_UNIX)
    s.settimeout(35)
    s.connect(at(name))
    f = s.makefile("rw")
    f.patience = s.settimeout
    return f


def ask(f, command, arguments=None):
    f.write(json.dumps({"execute": command, **({"arguments": arguments} if arguments else {})}) + "\n")
    f.flush()
    while True:
        answer = json.loads(f.readline())
        if "error" in answer:
            sys.exit(answer["error"]["desc"])
        if "return" in answer:  # Anything else is news about the machine.
            return answer["return"]


def machine(command, arguments=None):
    f = connect("qmp.sock")
    f.readline()
    ask(f, "qmp_capabilities")
    return ask(f, command, arguments)


def start(size):
    width, height = size or ("1920", "1080")
    code = CODE
    accel = "kvm" if KVM else "tcg,thread=multi"
    if ARM:
        # A newer one than this makes emulation slower: it signs pointers.
        board = ["qemu-system-aarch64", "-machine", "virt", "-accel", accel, "-cpu", "host" if KVM else "cortex-a76"]
        screen = "virtio-gpu-pci"
    else:
        # The machine's own watchdog really restarts it, as on a real board.
        board = ["qemu-system-x86_64", "-machine", "q35", "-accel", accel, "-cpu", "host" if KVM else "max",
                 "-global", "ICH9-LPC.noreboot=off"]
        screen = "virtio-vga"
        if os.path.exists(at("secure")):
            code = SECURE
            # Only what the processor does in this mode may change the keys.
            board[2] += ",smm=on"
            board += ["-global", "driver=cfi.pflash01,property=secure,value=on"]
    subprocess.check_call([
        *board, "-smp", "4", "-m", os.environ.get("CRUMPET_MEMORY", "3500"),
        # Crumpet OS takes its machine ID from this, so it has to stay the same between starts.
        "-uuid", "6f0c2f1e-5a1b-4c2d-9e3f-0123456789ab",
        "-drive", f"if=pflash,format=raw,readonly=on,file={FIRMWARE}/{code}",
        "-drive", f"if=pflash,format=raw,file={at('vars.fd')}",
        "-drive", f"if=none,id=disk,format=raw,file={at('disk.raw')},cache=unsafe",
        "-vga", "none", "-device", f"{screen},xres={width},yres={height}",
        "-device", "qemu-xhci", "-device", "usb-tablet", "-device", "usb-kbd",
        "-device", os.environ.get("CRUMPET_DISK", "virtio-blk-pci") + ",drive=disk",
        "-nic", "user,model=virtio", "-serial", f"file:{at('serial.log')}", "-display", "none",
        "-qmp", f"unix:{at('qmp.sock')},server=on,wait=off",
        "-chardev", f"socket,path={at('qga.sock')},server=on,wait=off,id=qga0", "-device", "virtio-serial",
        "-device", "virtserialport,chardev=qga0,name=org.qemu.guest_agent.0", "-daemonize",
        *os.environ.get("CRUMPET_QEMU", "").split(),
    ])


def secure_boot(trusts):
    if os.path.exists(at("secure")):
        os.remove(at("secure"))
    if trusts:
        subprocess.check_call(["virt-fw-vars", "--inplace", at("vars.fd"), "--enroll-microsoft", "--microsoft-db", trusts, "--secure-boot"])
        open(at("secure"), "w").close()


def someone_inside():
    """What is asked before the machine has started is lost, so this asks until there is an answer."""
    for patience in (3, 3, 3, 5, 10, 15):
        mine = int.from_bytes(os.urandom(4), "big")
        f = connect("qga.sock")
        f.patience(patience)
        try:
            f.write(json.dumps({"execute": "guest-sync", "arguments": {"id": mine}}) + "\n")
            f.flush()
            while json.loads(f.readline()).get("return") != mine:
                pass  # It is for somebody who gave up waiting.
            f.patience(35)
            return f
        except (TimeoutError, ValueError):
            pass  # Also a line that was cut off.
    sys.exit("Nobody answers inside.")


def run_inside(command):
    f = someone_inside()
    pid = ask(f, "guest-exec", {"path": "/bin/bash", "arg": ["-c", command], "capture-output": True})["pid"]
    while not (status := ask(f, "guest-exec-status", {"pid": pid}))["exited"]:
        time.sleep(0.4)
    for part, out in (("out-data", sys.stdout), ("err-data", sys.stderr)):
        out.write(base64.b64decode(status.get(part, "")).decode(errors="replace"))
    sys.exit(status.get("exitcode", 1))


def main():
    what, rest = (sys.argv[1], sys.argv[2:]) if len(sys.argv) > 1 else ("", [])
    if what == "start" and rest:
        os.makedirs(HERE, exist_ok=True)
        subprocess.check_call(["cp", "--sparse=always", rest[0], at("disk.raw")])
        os.truncate(at("disk.raw"), 32 << 30)
        shutil.copy(f"{FIRMWARE}/{VARS}", at("vars.fd"))
        secure_boot(os.environ.get("CRUMPET_SECURE_BOOT", ""))
        start(rest[1:3])
    elif what == "again":
        start(rest[:2])
    elif what == "sh" and rest:
        run_inside(rest[0])
    elif what == "shot" and rest:
        machine("screendump", {"filename": os.path.abspath(rest[0]), "format": "png"})
    elif what == "key" and rest:
        for keys in rest:
            machine("send-key", {"keys": [{"type": "qcode", "data": key} for key in keys.split("+")]})
            time.sleep(0.5)
    elif what == "tap" and len(rest) == 2:
        # It is the left button of a tablet, which programs for fingers take as well.
        place = [{"type": "abs", "data": {"axis": axis, "value": round(float(at) / 100 * 0x7fff)}} for axis, at in zip("xy", rest)]
        for events in (place, *([{"type": "btn", "data": {"button": "left", "down": down}}] for down in (True, False))):
            machine("input-send-event", {"events": events})
            # An emulated phone once took so long over this that its home screen took the touch for a held one.
            time.sleep(0.1 if KVM or events is place else 0.02)
    elif what == "reset":
        machine("system_reset")
    elif what == "quit":
        machine("quit")
    else:
        sys.exit(__doc__)


main()
