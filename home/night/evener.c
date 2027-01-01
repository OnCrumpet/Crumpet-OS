// "Softer loud sounds": makes what is loud softer and leaves the rest as it is, so that a film can be
// heard at night without an explosion waking the house. PipeWire runs it, see night.conf, as a LADSPA
// plugin: a plain library that gets sound and gives sound, and knows nothing else.
//
// What it does, and why:
//  1. Less of the lowest tones, which go through walls, and a little more of those that make words clear.
//  2. It measures how loud it is, left and right together, or a shot on one side would pull the picture
//     of the sound over to the other.
//  3. What is above `knee` is turned down by two thirds of what it is above it. What is below stays as
//     it is: switching this on never makes anything louder but the clear tones in 1, by 2 dB.
//  4. It looks five milliseconds ahead, which nobody sees in a film, so that it is softer by the time a
//     bang is heard, and not a moment later. Afterwards it comes back slowly, or one would hear it pump.
#include <ladspa.h>
#include <math.h>
#include <stdlib.h>

enum { IN_LEFT, IN_RIGHT, OUT_LEFT, OUT_RIGHT, PORTS };
static const float knee = -28, soft = 8, keeps = 1.f / 3, most = 0.89f; // dB, dB, and the highest sample, -1 dB

typedef struct { double b0, b1, b2, a1, a2, x1[2], x2[2], y1[2], y2[2]; } Tone;
typedef struct {
    LADSPA_Data *ports[PORTS];
    Tone low, words;
    double rate;
    float average, steady, loud; // how fast each follows
    // The last `ahead` samples of each: the sound, what it may be multiplied with, and what it will be.
    unsigned ahead, at;
    float *sound[2], *gains;
    double sum;
    // The smallest of the last `ahead` of what it may be: candidates in order, each with when it goes.
    struct { float gain; unsigned long long until; } *least;
    unsigned first, count;
    unsigned long long now;
    float gain;
} Evener;

/// The usual formulas of Robert Bristow-Johnson's "Cookbook formulae for audio EQ biquad filter coefficients".
static void lowShelf(Tone *tone, double rate, double at, double dB)
{
    const double A = pow(10, dB / 40), w = 2 * M_PI * at / rate, c = cos(w), s = 2 * sqrt(A) * sin(w) / 2 * M_SQRT2;
    const double a0 = (A + 1) + (A - 1) * c + s;
    *tone = (Tone){.b0 = A * ((A + 1) - (A - 1) * c + s) / a0, .b1 = 2 * A * ((A - 1) - (A + 1) * c) / a0, .b2 = A * ((A + 1) - (A - 1) * c - s) / a0,
                   .a1 = -2 * ((A - 1) + (A + 1) * c) / a0, .a2 = ((A + 1) + (A - 1) * c - s) / a0};
}
static void bell(Tone *tone, double rate, double at, double dB, double wide)
{
    const double A = pow(10, dB / 40), w = 2 * M_PI * at / rate, c = cos(w), s = sin(w) / (2 * wide), a0 = 1 + s / A;
    *tone = (Tone){.b0 = (1 + s * A) / a0, .b1 = -2 * c / a0, .b2 = (1 - s * A) / a0, .a1 = -2 * c / a0, .a2 = (1 - s / A) / a0};
}
static double through(Tone *t, int side, double x)
{
    const double y = t->b0 * x + t->b1 * t->x1[side] + t->b2 * t->x2[side] - t->a1 * t->y1[side] - t->a2 * t->y2[side];
    t->x2[side] = t->x1[side];
    t->x1[side] = x;
    t->y2[side] = t->y1[side];
    // Numbers that are too small to matter make some processors very slow.
    t->y1[side] = fabs(y) < 1e-15 ? 0 : y;
    return y;
}

static LADSPA_Handle make(const LADSPA_Descriptor *is, unsigned long rate)
{
    (void)is;
    Evener *e = calloc(1, sizeof *e);
    if (!e || rate < 8000)
        return free(e), NULL;
    e->rate = rate;
    e->ahead = rate / 200;
    e->sound[0] = malloc(e->ahead * sizeof(float));
    e->sound[1] = malloc(e->ahead * sizeof(float));
    e->gains = malloc(e->ahead * sizeof(float));
    e->least = malloc((e->ahead + 1) * sizeof *e->least);
    if (!e->sound[0] || !e->sound[1] || !e->gains || !e->least) {
        free(e->sound[0]), free(e->sound[1]), free(e->gains), free(e->least), free(e);
        return NULL;
    }
    return e;
}

static void begin(LADSPA_Handle it)
{
    Evener *e = it;
    lowShelf(&e->low, e->rate, 100, -5);
    bell(&e->words, e->rate, 2500, 2, 0.7);
    e->average = 1 - expf(-1 / (0.015f * e->rate));
    e->steady = 1 - expf(-1 / (0.5f * e->rate));
    e->loud = 0;
    e->at = e->first = e->count = 0;
    e->now = 0;
    e->gain = 1;
    e->sum = e->ahead;
    for (unsigned i = 0; i < e->ahead; i++)
        e->sound[0][i] = e->sound[1][i] = 0, e->gains[i] = 1;
}

static void connect(LADSPA_Handle it, unsigned long port, LADSPA_Data *where)
{
    if (port < PORTS)
        ((Evener *)it)->ports[port] = where;
}

/// What a sound this loud is multiplied with. `loud` is the square of it.
static float wanted(float loud)
{
    const float over = 10 * log10f(loud + 1e-12f) - knee;
    if (over <= -soft / 2)
        return 1;
    const float down = over >= soft / 2 ? over : (over + soft / 2) * (over + soft / 2) / (2 * soft);
    return powf(10, -down * (1 - keeps) / 20);
}

static void run(LADSPA_Handle it, unsigned long count)
{
    Evener *e = it;
    const unsigned size = e->ahead + 1;
    for (unsigned long i = 0; i < count; i++) {
        float x[2], high = 0, power = 0;
        for (int side = 0; side < 2; side++) {
            const float in = e->ports[IN_LEFT + side][i];
            // One sample that is no number, or a huge one, would otherwise stay in the sums for ever, and with it silence.
            x[side] = through(&e->words, side, through(&e->low, side, fabsf(in) <= 16 ? in : 0));
            high = fmaxf(high, fabsf(x[side]));
            power = fmaxf(power, x[side] * x[side]);
        }
        e->loud += e->average * (power - e->loud);
        float may = wanted(e->loud);
        if (high * may > most)
            may = most / high;
        // The smallest since `ahead` samples ago: then it down at once, back slowly, and that smoothed over the
        // same time. So no sample comes out higher than `most`, and nothing jumps.
        while (e->count && e->least[(e->first + e->count - 1) % size].gain >= may)
            e->count--;
        e->least[(e->first + e->count) % size].gain = may;
        e->least[(e->first + e->count++) % size].until = e->now + e->ahead;
        while (e->least[e->first].until <= e->now)
            e->first = (e->first + 1) % size, e->count--;
        const float least = e->least[e->first].gain;
        e->gain = least < e->gain ? least : e->gain + e->steady * (least - e->gain);
        e->sum += e->gain - e->gains[e->at];
        e->gains[e->at] = e->gain;
        const unsigned oldest = (e->at + 1) % e->ahead;
        for (int side = 0; side < 2; side++) {
            e->sound[side][e->at] = x[side];
            e->ports[OUT_LEFT + side][i] = e->sound[side][oldest] * (float)(e->sum / e->ahead);
        }
        e->at = oldest;
        e->now++;
        // Adding and taking away leaves a tiny rest each time.
        if (e->at == 0) {
            e->sum = 0;
            for (unsigned j = 0; j < e->ahead; j++)
                e->sum += e->gains[j];
        }
    }
}

static void end(LADSPA_Handle it)
{
    Evener *e = it;
    free(e->sound[0]), free(e->sound[1]), free(e->gains), free(e->least), free(e);
}

__attribute__((visibility("default"))) const LADSPA_Descriptor *ladspa_descriptor(unsigned long index)
{
    static const LADSPA_PortDescriptor ports[PORTS] = {LADSPA_PORT_AUDIO | LADSPA_PORT_INPUT, LADSPA_PORT_AUDIO | LADSPA_PORT_INPUT,
                                                       LADSPA_PORT_AUDIO | LADSPA_PORT_OUTPUT, LADSPA_PORT_AUDIO | LADSPA_PORT_OUTPUT};
    static const char *const names[PORTS] = {"In left", "In right", "Out left", "Out right"};
    static const LADSPA_PortRangeHint hints[PORTS];
    static const LADSPA_Descriptor evener = {
        .UniqueID = 0, .Label = "evener", .Properties = LADSPA_PROPERTY_HARD_RT_CAPABLE, .Name = "Softer loud sounds", .Maker = "Crumpet OS",
        .Copyright = "As Crumpet OS", .PortCount = PORTS, .PortDescriptors = ports, .PortNames = names, .PortRangeHints = hints,
        .instantiate = make, .connect_port = connect, .activate = begin, .run = run, .cleanup = end};
    return index ? NULL : &evener;
}
