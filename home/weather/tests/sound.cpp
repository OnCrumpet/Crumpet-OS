// Stands in for the sound server's library: writes down whether something is being played.
#include <pulse/simple.h>
#include <cstdio>
#include <cstdlib>
#include <unistd.h>

static void say(const char *what)
{
    FILE *file = fopen(getenv("CRUMPET_SOUND"), "w");
    if (file) {
        fputs(what, file);
        fclose(file);
    }
}

pa_simple *pa_simple_new(const char *, const char *, pa_stream_direction_t, const char *, const char *,
                         const pa_sample_spec *, const pa_channel_map *, const pa_buffer_attr *, int *)
{
    static char it;
    return reinterpret_cast<pa_simple *>(&it);
}

int pa_simple_write(pa_simple *, const void *data, size_t bytes, int *)
{
    const char *at = static_cast<const char *>(data);
    for (size_t i = 0; i < bytes; ++i)
        if (at[i]) {
            say("on");
            break;
        }
    usleep(20000);
    return 0;
}

int pa_simple_flush(pa_simple *, int *) { return 0; }
void pa_simple_free(pa_simple *) { say("off"); }
