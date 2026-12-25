#!/usr/bin/env python3
"""make-filters.py NETWORKS OUT

Writes the steps of each filter as small programs for the graphics chip, which the effect in
upscaler.cpp runs one after the other. NETWORKS holds the trained networks as mpv shaders:
fsrcnnx.glsl (LGPL-3.0-or-later) and anime4k.glsl (MIT). Their notices stay in what is written.

Each filter is a folder with numbered .frag files and "steps", one line for each:
NAME WIDTH HEIGHT KIND INPUTS. 1 1 is the size of the video and 2 2 the size of the screen. KIND
is what a pixel holds: rgb or rgba8 for colours, r or rgba for the numbers in between.

The effect gives SCREEN, the window as it would have been drawn. A browser has already
enlarged the video in it, with the plainest method there is. Both are at the size of the screen.
"""
import os, re, sys

networks, out = sys.argv[1:]

HEAD = """#version 300 es
precision highp float;precision highp int;precision highp sampler2D;
in vec2 P;out vec4 O;
"""

# Takes the browser's enlargement back. Between two pixels a and b it drew 3/4 a + 1/4 b and
# 1/4 a + 3/4 b, so (-1 3 3 -1)/4 of four neighbours gives the pixel of the video, exactly.
# The two in the middle weigh the same, so one look between them reads both.
VIDEO = """void main(){
vec2 p=vec2(P.x,1.-P.y),d=2./vec2(textureSize(T0,0))*.75;
#define S(x,y) texture(T0,p+d*vec2(x,y)).rgb
O=vec4(clamp(2.25*S(0,0)-.375*(S(-1,0)+S(1,0)+S(0,-1)+S(0,1))+.0625*(S(-1,-1)+S(1,-1)+S(-1,1)+S(1,1)),0.,1.),1);}
"""
# Menus, subtitles and real 4K have detail that a video enlarged by the browser cannot have:
# there, enlarging VIDEO the plain way again does not give back what is on the screen.
DETAIL = """void main(){
vec2 h=.25/vec2(textureSize(T1,0));float e=0.;
for(int i=0;i<4;i++){vec2 q=P+h*vec2(i%2*2-1,i/2*2-1);
vec3 v=abs(texture(T0,vec2(q.x,1.-q.y)).rgb-texture(T1,q).rgb);e=max(e,max(v.r,max(v.g,v.b)));}
O=vec4(smoothstep(.024,.08,e),0,0,1);}
"""
# The edges of a letter count as the letter.
KEEP = """void main(){
vec2 d=1.5/vec2(textureSize(T0,0));
O=vec4(max(texture(T0,P).r,max(max(texture(T0,P+d).r,texture(T0,P-d).r),max(texture(T0,P+d*vec2(1,-1)).r,texture(T0,P-d*vec2(1,-1)).r))),0,0,1);}
"""
LUMA = "vec3(.2126,.7152,.0722)"
# "split" shows the plain picture on the left and the enlarged one on the right.
FINISH = """uniform int split;
void main(){
vec2 q=vec2(P.x,1.-P.y);vec3 s=texture(T0,P).rgb,n=%s;
O=vec4(mix(clamp(n,0.,1.),s,texture(T1,q).r),1);
if(split==1){if(P.x<.5)O.rgb=s;if(abs(P.x-.5)<.001)O.rgb=vec3(1,.82,.25);}}
"""


class Filter:
    def __init__(self, name, notice=""):
        self.folder, self.notice, self.steps = os.path.join(out, name), notice, []
        os.makedirs(self.folder, exist_ok=True)
        self.step("VIDEO", 1, 1, "rgb", ["SCREEN"], VIDEO)

    def step(self, name, wide, high, kind, inputs, program):
        looks = "".join(f"uniform sampler2D T{i};\n" for i in range(len(inputs)))
        with open(f"{self.folder}/{len(self.steps):02}.frag", "w") as f:
            f.write(HEAD + self.notice + looks + program)
        self.steps.append(f"{name} {wide} {high} {kind} {' '.join(inputs)}")

    def finish(self, picture, colour):
        self.step("DETAIL", 1, 1, "r", ["SCREEN", "VIDEO"], DETAIL)
        self.step("KEEP", 1, 1, "r", ["DETAIL"], KEEP)
        self.step("OUT", 2, 2, "rgba8", ["SCREEN", "KEEP", picture, "VIDEO"], FINISH % colour)
        with open(f"{self.folder}/steps", "w") as f:
            f.write("\n".join(self.steps) + "\n")


def network(name):
    text = open(f"{networks}/{name}.glsl").read()
    notice = text[:text.index("//!")]
    only_light = "//!HOOK LUMA" in text
    f = Filter(name, notice)
    whole = "LUMA" if only_light else "MAIN"
    if only_light:
        f.step("LUMA", 1, 1, "r", ["VIDEO"], f"void main(){{O=vec4(dot(texture(T0,P).rgb,{LUMA}),0,0,1);}}\n")
    parts = re.findall(r"((?:^//!.*\n)+)((?:(?!//!).*\n?)+)", text[len(notice):], re.M)
    for i, (head, program) in enumerate(parts):
        head = [line[3:].split(None, 1) for line in head.splitlines()]
        inputs = [h[1].strip() for h in head if h[0] == "BIND"]
        last = i == len(parts) - 1
        name_of_step = "BIG" if last else next(h[1].strip() for h in head if h[0] == "SAVE")
        # What mpv calls these things.
        words = "".join(
            f"#define {n}_pos P\n#define {n}_size vec2(textureSize(T{k},0))\n#define {n}_pt (1./{n}_size)\n"
            f"#define {n}_tex(p) texture(T{k},(p))\n#define {n}_texOff(o) texture(T{k},P+{n}_pt*vec2(o))\n"
            for k, n in enumerate(inputs))
        size = 2 if last else 1
        f.step(name_of_step, size, size, "rgba" if not last else "r" if only_light else "rgb", ["VIDEO" if n == "MAIN" else n for n in inputs],
               words + program + "\nvoid main(){O=hook();}\n")
    f.finish("BIG", f"texture(T3,q).rgb+texture(T2,q).r-dot(texture(T3,q).rgb,{LUMA})" if only_light else "texture(T2,q).rgb")


# Not a network: the usual way to enlarge well (Lanczos), first sideways, then downwards.
def lanczos():
    from math import pi, sin
    def weight(x): return 3 * sin(pi * x) * sin(pi * x / 3) / (pi * x) ** 2
    near = [weight(x + .25) for x in range(-3, 3)]  # A quarter of a pixel past the middle of one.
    near = [w / sum(near) for w in near]
    f = Filter("lanczos")
    for name, high, picture, axis in ("WIDE", 1, "VIDEO", "x"), ("BIG", 2, "WIDE", "y"):
        f.step(name, 2, high, "rgba" if high == 1 else "rgb", [picture], f"""void main(){{
ivec2 at=ivec2(gl_FragCoord.xy),end=textureSize(T0,0)-1;int s=at.{axis}%2*2-1;at.{axis}/=2;
float w[6]=float[6]({",".join(f"{w:.6f}" for w in near)});vec3 c=vec3(0);
for(int i=0;i<6;i++){{ivec2 q=at;q.{axis}-=s*(i-3);c+=w[i]*texelFetch(T0,clamp(q,ivec2(0),end),0).rgb;}}
O=vec4(c,1);}}
""")
    f.finish("BIG", "texture(T2,q).rgb")


network("fsrcnnx")
network("anime4k")
lanczos()
