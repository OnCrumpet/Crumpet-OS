// Is loaded before the real libraries. Instead of the sound server's it writes down whether something
// is being played, and the clock on the wall can be set, by the seconds in a file.
#include <pulse/simple.h>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sys/syscall.h>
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

extern "C" int clock_gettime(clockid_t which, timespec *at) noexcept
{
    const long said = syscall(SYS_clock_gettime, which, at);
    if (said == 0 && which == CLOCK_REALTIME)
        if (FILE *file = fopen(getenv("CRUMPET_SHIFT"), "r")) {
            long by = 0;
            if (fscanf(file, "%ld", &by) == 1)
                at->tv_sec += by;
            fclose(file);
        }
    return int(said);
}
