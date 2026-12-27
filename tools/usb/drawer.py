#!/usr/bin/env python3
"""A drawer full of pretend USB devices, to plug into a virtual machine and take out again.

drawer.py FOLDER qemu                 what QEMU has to be started with, for ports that these fit into
drawer.py FOLDER open [SECONDS]       opens the drawer, and stays until "close". So long a device may take
                                      to be taken, 20 when it is not said
drawer.py FOLDER plug DEVICE [FILE]   plugs it in, and waits until the machine has taken it
drawer.py FOLDER unplug DEVICE        pulls it out, as someone would, without telling anybody first
drawer.py FOLDER press DEVICE BUTTON... [for SECONDS]
drawer.py FOLDER did DEVICE WHAT [SECONDS]   waits for the machine to have done that with the device
drawer.py FOLDER loose DEVICE [TIMES] a cable that slips in and out
drawer.py FOLDER in                   what is plugged in
drawer.py FOLDER close
drawer.py list                        what there is, and which buttons each has

FOLDER is where the sockets are. FILE is a disk image for a stick, or a folder of pictures for a phone or camera.
README.md says how it works, and what it cannot show.
"""
import asyncio, os, socket, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import disks, hid, others, pads, sound
from wire import Cable

PORTS = 8
DEVICES = {
    "xbox": pads.XboxSeries, "xbox-elite": pads.XboxElite, "xbox360": pads.Xbox360, "8bitdo": pads.EightBitDo, "ps4": pads.PlayStation4, "ps5": pads.PlayStation5, "ps5-edge": pads.PlayStation5Edge,
    "switch": pads.SwitchPro, "cheap-pad": pads.CheapPad, "old-joystick": pads.OldJoystick,
    "keyboard": hid.Keyboard, "macro-pad": hid.MacroPad, "mouse": hid.Mouse, "air-remote": hid.AirRemote, "security-key": hid.SecurityKey,
    "headset": sound.Headset, "wireless-headset": sound.WirelessHeadset, "speakers": sound.Speakers, "microphone": sound.Microphone, "hi-fi": sound.Converter, "piano": others.Piano,
    "webcam": others.Webcam, "printer": others.Printer, "network": others.Network, "bluetooth": others.Bluetooth,
    "stick": disks.Disk, "disk": disks.HardDisk, "card-reader": disks.CardReader, "locked-stick": disks.Protected, "worn-stick": disks.Worn,
    "phone": disks.Phone, "camera": disks.Camera,
    "mute": others.Mute, "liar": others.Liar, "odd-name": others.OddName,
}
NEEDS_FILE = ("stick", "disk", "locked-stick", "worn-stick")
MAY_HAVE_FILE = ("phone", "camera")


def for_qemu(folder):
    """A USB controller of its own, so that these never take a port from anything else."""
    words = ["-device", f"qemu-xhci,id=drawer,p2={PORTS},p3={PORTS}"]
    for n in range(1, PORTS + 1):
        words += ["-chardev", f"socket,id=drawer{n},path={folder}/usb-{n},server=on,wait=off", "-device", f"usb-redir,chardev=drawer{n},bus=drawer.0,port={n}"]
    return words


class Drawer:
    def __init__(self, folder, patience=20):
        self.folder, self.patience, self.plugged, self.closed = folder, float(patience), {}, asyncio.Event()

    def device(self, name):
        if name not in self.plugged:
            raise ValueError(f"{name} is not plugged in")
        return self.plugged[name][0]

    async def plug(self, name, path=None, seconds=None):
        seconds = seconds or self.patience
        if name not in DEVICES:
            raise ValueError(f"there is no {name}")
        if name in self.plugged:
            raise ValueError(f"{name} is plugged in already")
        if (name in NEEDS_FILE) != bool(path) and not (path and name in MAY_HAVE_FILE):
            raise ValueError(f"{name} needs {'a file' if name in NEEDS_FILE else 'no file'}")
        device = DEVICES[name](os.path.abspath(path)) if path else DEVICES[name]()
        port = next((n for n in range(1, PORTS + 1) if n not in [p for _, p, _ in self.plugged.values()]), None)
        if not port:
            raise ValueError("every port is taken")
        cable = Cable(device, *await asyncio.open_unix_connection(f"{self.folder}/usb-{port}"))
        task = asyncio.create_task(cable.run())
        self.plugged[name] = device, port, task
        task.add_done_callback(lambda _: self.plugged.pop(name) if self.plugged.get(name, (0, 0, 0))[2] is task else None)
        try:
            await asyncio.wait_for(cable.taken.wait(), seconds)
        except TimeoutError:
            # That is how the broken ones end, and it stays in the port as they would.
            raise ValueError(f"the machine did not take {name} in {seconds:g} seconds") from None

    async def unplug(self, name):
        cable, task = self.device(name).cable, self.plugged[name][2]
        await cable.pull()
        task.cancel()
        await asyncio.wait([task])

    async def do(self, what, *rest):
        if what == "plug" and len(rest) in (1, 2):
            await self.plug(*rest)
        elif what == "unplug" and len(rest) == 1:
            await self.unplug(*rest)
        elif what == "press" and len(rest) > 1:
            name, *buttons = rest
            seconds = 0.1
            if len(buttons) > 2 and buttons[-2] == "for":
                seconds, buttons = float(buttons[-1]), buttons[:-2]
            for button in buttons:
                await self.device(name).press(button, seconds)
                await asyncio.sleep(0.3)
        elif what == "did" and len(rest) in (2, 3):
            device, end = self.device(rest[0]), asyncio.get_running_loop().time() + float(rest[2] if len(rest) == 3 else 10)
            while rest[1] not in device.did:
                if asyncio.get_running_loop().time() > end:
                    raise ValueError(f"nothing {rest[1]} the {rest[0]}: only {sorted(device.did)}")
                await asyncio.sleep(0.1)
        elif what == "loose" and len(rest) in (1, 2):
            seen = False
            for _ in range(int(rest[1]) if len(rest) == 2 else 5):
                try:
                    await self.plug(rest[0], seconds=self.patience / 50)
                except ValueError as wrong:
                    if "did not take" not in str(wrong):
                        raise
                cable = self.device(rest[0]).cable
                await self.unplug(rest[0])
                seen = seen or cable.asked_once
            if not seen:
                raise ValueError(f"the machine never noticed {rest[0]}")
        elif what == "in" and not rest:
            return "\n".join(self.plugged)
        elif what == "close" and not rest:
            self.closed.set()
        else:
            raise ValueError("it does not know that")
        return ""

    async def hear(self, reader, writer):
        try:
            words = (await reader.read(4096)).decode().split("\0")
            answer = "ok " + await self.do(*words)
        except (ValueError, TypeError, OSError) as wrong:
            answer = f"no {wrong}"
        writer.write(answer.encode())
        await writer.drain()
        writer.close()

    async def open(self):
        async with await asyncio.start_unix_server(self.hear, f"{self.folder}/drawer"):
            await self.closed.wait()
        for _, _, task in list(self.plugged.values()):
            task.cancel()


def ask(folder, *words):
    """Tells an open drawer what to do. Returns what it says, or stops with why it could not."""
    with socket.socket(socket.AF_UNIX) as s:
        s.connect(f"{folder}/drawer")
        s.sendall("\0".join(words).encode())
        s.shutdown(socket.SHUT_WR)
        answer = b"".join(iter(lambda: s.recv(4096), b"")).decode()
    good, _, words = answer.partition(" ")
    if good != "ok":
        raise ValueError(words or "the drawer closed")
    return words


def main():
    if sys.argv[1:] == ["list"]:
        for name, kind in DEVICES.items():
            print(f"{name:13} {' '.join(kind.__doc__.split('. ')[0].split()).rstrip('.')}.", *(["\n" + " " * 14 + " ".join(kind.BUTTONS)] if kind.BUTTONS else []))
        return
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    folder, what, *rest = os.path.abspath(sys.argv[1]), *sys.argv[2:]
    if what == "qemu":
        print(*for_qemu(folder), sep="\n")
    elif what == "open":
        asyncio.run(Drawer(folder, *rest).open())
    else:
        if what == "plug" and len(rest) == 2:
            rest[1] = os.path.abspath(rest[1])  # The drawer may have been opened somewhere else.
        try:
            if said := ask(folder, what, *rest):
                print(said)
        except (ValueError, OSError) as wrong:
            sys.exit(f"The drawer says no: {wrong}")


if __name__ == "__main__":
    main()
