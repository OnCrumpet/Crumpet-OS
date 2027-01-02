#!/usr/bin/env python3
"""A pretend phone modem with a pretend network, to try calls and texts without a phone.

modem.py SOCKET CONTROL [LOG]
modem.py --pty CONTROL [LOG]

It speaks what the simplest real modems speak, AT commands (3GPP TS 27.007 and 27.005), so that the
real ModemManager uses it like any other. SOCKET is where QEMU puts the other end of a USB serial
adapter; --pty makes a terminal instead and prints its name. On the socket CONTROL, one line each:

    ring NUMBER             someone calls
    text NUMBER WORDS       someone sends a text
    hangup                  the other side ends the call
    network off|on          it loses its network, and finds it again
    keep on|off             it does not let go of a call when told to
    refuse NUMBER           the network does not take calls to this number any more

With MODEM=no-sim in the environment there is no SIM card in it. The SIM card names one emergency number,
555012. It is invented, for the tests: nobody has to type a real one.

Whoever is called from the device answers after two seconds. Nothing here is a network: no call or
text can leave it. What happens is written to LOG, a line for each thing.
"""
import datetime, os, pty, re, select, socket, sys, time, tty

SMSC = "+16135550100"
log = open(sys.argv[3], "a", buffering=1) if len(sys.argv) > 3 else sys.stdout


def happened(what):
    print(what, file=log, flush=True)


# --- Texts, as they travel (3GPP TS 23.040)

GSM = "@£$¥èéùìòÇ\nØø\rÅåΔ_ΦΓΛΩΠΨΣΘΞ\x1bÆæßÉ !\"#¤%&'()*+,-./0123456789:;<=>?¡ABCDEFGHIJKLMNOPQRSTUVWXYZÄÖÑÜ§¿abcdefghijklmnopqrstuvwxyzäöñüà"


def swapped(digits):
    digits += "F" * (len(digits) % 2)
    return "".join(b + a for a, b in zip(digits[::2], digits[1::2]))


def address(number):
    digits = number.lstrip("+")
    return f"{len(digits):02X}{'91' if number[0] == '+' else '81'}{swapped(digits)}"


def incoming_pdu(number, words):
    """A text on its way to the device. Always in UCS-2, which holds every letter."""
    center = "91" + swapped(SMSC[1:])
    now = datetime.datetime.now(datetime.timezone.utc).strftime("%y%m%d%H%M%S")
    body = words.encode("utf-16-be")
    assert len(body) <= 140, "too long for one text"
    return f"{len(center) // 2:02X}{center}04{address(number)}0008{swapped(now)}00{len(body):02X}{body.hex().upper()}"


def read_outgoing(pdu):
    """The number and the words of a text the device sends."""
    data = bytes.fromhex(pdu)
    at = 1 + data[0]
    kind, at = data[at], at + 2
    length, international = data[at], data[at + 1] & 0x70 == 0x10
    end = at + 2 + (length + 1) // 2
    number = ("+" if international else "") + swapped(data[at + 2:end].hex().upper()).rstrip("F")
    coding = data[end + 1]
    at = end + 2 + {0: 0, 2: 1}.get(kind >> 3 & 3, 7)
    length, body = data[at], data[at + 1:]
    skip = body[0] + 1 if kind & 0x40 else 0
    if coding & 0x0C == 8:
        return number, body[skip:length].decode("utf-16-be")
    if coding & 0x0C == 4:
        return number, body[skip:length].decode("latin-1")
    bits = int.from_bytes(body, "little")
    first = (skip * 8 + 6) // 7
    return number, "".join(GSM[bits >> 7 * i & 127] for i in range(first, length))


# --- The modem

ANSWERS = {
    "+CGMI": "Crumpet", "+GMI": "Crumpet", "+CGMM": "Pretend modem", "+GMM": "Pretend modem",
    "+CGMR": "1", "+GMR": "1", "+CGSN": "490154203237518", "+GSN": "490154203237518",
    "+GCAP": "+GCAP: +CGSM", "+CIMI": "302990123456789", "+CPIN?": "+CPIN: READY",
    "+CFUN?": "+CFUN: 1", "+CSQ": "+CSQ: 20,99", "+CSCS=?": '+CSCS: ("GSM","UCS2")',
    "+CSCS?": '+CSCS: "GSM"', "+CREG?": "+CREG: 2,1", "+CGREG?": "+CGREG: 2,1",
    "+CNUM": '+CNUM: "","+16135550199",145', "+CMGF=?": "+CMGF: (0)", "+CMGF?": "+CMGF: 0",
    "+CPMS=?": '+CPMS: ("ME"),("ME"),("ME")', "+CNMI=?": "+CNMI: (0-2),(0-2),(0,2),(0,1),(0,1)",
    "+CLCC=?": "", "+CLCK=?": '+CLCK: ("SC")', "+CUSD=?": "+CUSD: (0-2)", "+WS46=?": "+WS46: (22)",
    "+CGDCONT=?": '+CGDCONT: (1-4),"IP",,,(0),(0)', "+CGDCONT?": "", "+CSMS?": "+CSMS: 0,1,1,1",
    # The SIM card's own number, which is read straight from it.
    "+CRSM=176,12258,0,0,10": '+CRSM: 144,0,"981010325476981032F4"',
    # How long the network's code is: two digits after the country's three.
    "+CRSM=176,28589,0,0,4": '+CRSM: 144,0,"00000002"',
    # Its emergency numbers, three bytes each, with the digits of a byte the wrong way round.
    "+CRSM=176,28599,0,0,15": '+CRSM: 144,0,"550521' + "F" * 24 + '"',
}


class Modem:
    def __init__(self, write):
        self.write = write
        self.texts, self.numbers, self.parts = {}, 0, 0
        self.call = None  # [direction, state, number, when it changes]
        self.sim, self.network, self.refused, self.dropped = os.environ.get("MODEM") != "no-sim", True, set(), set()
        self.keeps = False
        self.operator_format, self.wants_body, self.next_ring = 0, None, 0

    def say(self, *lines):
        self.write("".join(f"\r\n{line}\r\n" for line in lines if line).encode())

    def command(self, line):
        if self.wants_body:
            what, self.wants_body = self.wants_body, None
            number, words = read_outgoing(line)
            self.parts += 1
            happened(f"sent {number} {words}")
            return self.say(f"+{what}: {self.parts}", "OK")
        command = re.sub(r"^AT", "", line, flags=re.I)
        if command.startswith("+CMGS="):
            self.wants_body = "CMGS"
            return self.write(b"\r\n> ")
        if command.startswith("D") and command.endswith(";"):
            number = command[1:-1]
            if number in self.refused:
                happened(f"refuses {number}")
                return self.say("ERROR")
            if self.call:
                happened(f"is busy for {number}")
                return self.say("ERROR")
            happened(f"calls {number}")
            self.call = [0, 2, number, time.monotonic() + 2]
            return self.say("OK")
        if command == "A" and self.call and self.call[1] == 4:
            self.call[1] = 0
            happened(f"answers {self.call[2]}")
            return self.say("OK")
        # The last two end one call of several, by its number, and a call that nobody has taken.
        if command in ("+CHUP", "H", "+CHLD=11", "+CHLD=0") and self.call:
            if self.keeps:
                happened(f"keeps {self.call[2]} at {command}")
                return self.say("ERROR")
            happened(f"ends {self.call[2]}")
            self.call = None
            return self.say("OK")
        if command.startswith("+VTS="):
            happened(f"tone {command[5:]}")
            return self.say("OK")
        if command == "+CLCC":
            c = self.call
            return self.say(f'+CLCC: 1,{c[0]},{c[1]},0,0,"{c[2]}",{145 if c[2][0] == "+" else 129}' if c else "", "OK")
        if m := re.fullmatch(r"\+COPS=3,(\d)", command):
            self.operator_format = int(m[1])
            return self.say("OK")
        if command == "+COPS?":
            if not self.network:
                return self.say("+COPS: 0", "OK")
            name = "30299" if self.operator_format == 2 else "Pretend network"
            return self.say(f'+COPS: 0,{self.operator_format},"{name}",2', "OK")
        if command.startswith("+CPMS") and command != "+CPMS=?":
            used = f"{len(self.texts)},50"
            return self.say(f'+CPMS: "ME",{used},"ME",{used},"ME",{used}' if command.endswith("?")
                            else f"+CPMS: {used},{used},{used}", "OK")
        if m := re.fullmatch(r"\+CMGR=(\d+)", command):
            pdu = self.texts.get(int(m[1]))
            return self.say(f"+CMGR: 1,,{len(pdu) // 2 - 8}\r\n{pdu}", "OK") if pdu else self.say("+CMS ERROR: 321")
        if m := re.fullmatch(r"\+CMGD=(\d+).*", command):
            self.texts.pop(int(m[1]), None)
            return self.say("OK")
        if command == "+CMGL=4":
            return self.say(*(f"+CMGL: {i},1,,{len(p) // 2 - 8}\r\n{p}" for i, p in self.texts.items()), "OK")
        if not self.sim and command in ("+CPIN?", "+CIMI") or not self.sim and command.startswith(("+CRSM", "+CNUM")):
            return self.say("+CME ERROR: 10")
        if not (self.sim and self.network) and command in ("+CREG?", "+CGREG?"):
            return self.say(f"{command[:-1]}: 2,0", "OK")
        if command in ANSWERS:
            return self.say(ANSWERS[command], "OK")
        # Settings are agreed to. Questions about anything else are not understood.
        self.say("ERROR" if command.endswith("?") or command.startswith(("+CRSM", "+CSIM", "$", "^", "*", "%")) else "OK")

    def control(self, line):
        what, _, rest = line.partition(" ")
        if what == "ring":
            self.call = [1, 4, rest, 0]
            self.next_ring = 0
        elif what == "text":
            number, _, words = rest.partition(" ")
            self.numbers += 1
            self.texts[self.numbers] = incoming_pdu(number, words)
            self.say(f'+CMTI: "ME",{self.numbers}')
        elif what == "network":
            self.network = rest == "on"
            self.say(f"+CREG: {int(self.network)}", f"+CGREG: {int(self.network)}")
        elif what == "keep":
            self.keeps = rest == "on"
        elif what == "refuse":
            self.refused.add(rest)
        elif what == "drop":
            self.dropped.add(rest)
        elif what == "hangup" and self.call:
            self.call = None
            self.say("NO CARRIER")

    def tick(self):
        now = time.monotonic()
        if self.call and self.call[1] == 2 and self.call[2] in self.dropped and now > self.call[3] - 1:
            happened(f"drops {self.call[2]}")
            self.call = None
            self.say("NO CARRIER")
        if self.call and self.call[1] == 2 and now > self.call[3]:
            self.call[1] = 0
            happened(f"answered by {self.call[2]}")
        if self.call and self.call[1] == 4 and now > self.next_ring:
            self.next_ring = now + 3
            self.say("+CRING: VOICE", f'+CLIP: "{self.call[2]}",145,,,,0')


def main():
    where, control = sys.argv[1:3]
    if where == "--pty":
        line, other = pty.openpty()
        tty.setraw(other)
        print(os.ttyname(other), flush=True)
    else:
        connection = socket.socket(socket.AF_UNIX)
        connection.connect(where)
        line = connection.detach()
    modem = Modem(lambda data: os.write(line, data))
    if os.path.exists(control):
        os.unlink(control)
    asks = socket.socket(socket.AF_UNIX)
    asks.bind(control)
    asks.listen()
    waiting = b""
    while True:
        ready, _, _ = select.select([line, asks], [], [], 0.2)
        if line in ready:
            data = os.read(line, 4096)
            if not data:
                return
            waiting += data
            while m := re.search(rb"[\r\n\x1a]", waiting):
                one, waiting = waiting[:m.start()].decode("latin-1").strip(), waiting[m.end():]
                if one:
                    modem.command(one)
        if asks in ready:
            with asks.accept()[0] as s, s.makefile() as f:
                for one in f:
                    modem.control(one.rstrip("\n"))
        modem.tick()


main()
