/* PS4 entry point: prepare /data, log to a file, start the runtime with the
 * software renderer on a large stack. */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <string>
#include <fcntl.h>
#include <pthread.h>
#include <sys/stat.h>
#include <ctime>
#include <unistd.h>
#include "psx_fiber.h"

extern "C" int sceSystemServiceParamGetInt(int id, int *value);

int psx_runtime_main(int argc, char **argv);    /* main.cpp, -Dmain=... */
extern uint64_t s_frame_count;                  /* debug_server.c */
extern "C" int orbis_log_fd;                     /* orbis_fixes.c */

#define DATA ORBIS_DATA

/* Start-up markers: shows how far the app got even if the log stays empty. */
extern "C" void orbis_mark(const char *what)
{
    FILE *f = fopen(DATA "/boot.txt", "a");
    if (f) { fprintf(f, "%s\n", what); fclose(f); }
    printf("orbis: %s\n", what);
}

static void make_parents(const std::string &path)
{
    for (size_t i = 1; (i = path.find('/', i)) != std::string::npos; i++)
        mkdir(path.substr(0, i).c_str(), 0777);
}

static bool copy_file(const std::string &from, const std::string &to)
{
    FILE *in = fopen(from.c_str(), "rb");
    if (!in) { printf("orbis: cannot read %s\n", from.c_str()); return false; }
    make_parents(to);
    FILE *out = fopen(to.c_str(), "wb");
    if (!out) { printf("orbis: cannot write %s\n", to.c_str()); fclose(in); return false; }
    static char buf[1 << 16];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) fwrite(buf, 1, n, out);
    fclose(in);
    fclose(out);
    return true;
}

static void install_files()
{
    FILE *list = fopen("/app0/assets/files.txt", "r");
    if (!list) { orbis_mark("files.txt missing"); return; }
    char line[512];
    int ok = 0, bad = 0;
    while (fgets(line, sizeof line, list)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0]) continue;
        if (copy_file(std::string("/app0/assets/data/") + line, std::string(DATA "/") + line)) ok++;
        else bad++;
    }
    fclose(list);
    char msg[64];
    snprintf(msg, sizeof msg, "files installed %d, failed %d", ok, bad);
    orbis_mark(msg);
}

static void on_terminate()
{
    try {
        if (std::current_exception()) std::rethrow_exception(std::current_exception());
        orbis_mark("terminate without exception");
    } catch (const std::exception &e) {
        orbis_mark((std::string("unhandled exception: ") + e.what()).c_str());
    } catch (...) {
        orbis_mark("unhandled unknown exception");
    }
    for (;;) sleep(1);
}
static void on_exit_called() { orbis_mark("exit() was called"); }

static void *heartbeat(void *)
{
    for (int s = 2;; s += 2) {
        sleep(2);
        if (s > 120) return nullptr;
        printf("orbis: t=%ds guest frame %llu\n", s, (unsigned long long)s_frame_count);
    }
}

/* The C library knows no time zone by itself: take it from the console's
 * settings (minutes east of UTC plus summer time). */
static void set_time_zone()
{
    int zone = 0, summer = 0;
    if (sceSystemServiceParamGetInt(4, &zone)) zone = 0;
    if (sceSystemServiceParamGetInt(5, &summer)) summer = 0;
    int minutes = zone + (summer ? 60 : 0), a = minutes < 0 ? -minutes : minutes;
    char tz[32];
    snprintf(tz, sizeof tz, "LOC%c%d:%02d", minutes < 0 ? '+' : '-', a / 60, a % 60);   /* POSIX: inverted */
    setenv("TZ", tz, 1);
    tzset();
    /* check line for the file times shown in the save state menu */
    struct stat st;
    if (!stat(DATA "/boot.txt", &st)) {
        char when[32];
        struct tm tmv;
        localtime_r(&st.st_mtime, &tmv);
        strftime(when, sizeof when, "%Y-%m-%d %H:%M", &tmv);
        printf("orbis: TZ %s, boot.txt %lld bytes, written %s\n", tz, (long long)st.st_size, when);
    }
}

static void run_runtime(void *)
{
    static const char *args[] = {
        DATA "/" ORBIS_EXE, "--no-launcher", "--renderer", "software",
        "--game", DATA "/game.toml", "--disc", "/app0/assets/disc/" ORBIS_CUE,
        "--memcard-dir", DATA "/saves", nullptr };
    orbis_mark("runtime main");
    int rc = psx_runtime_main(10, const_cast<char **>(args));
    char msg[64];
    snprintf(msg, sizeof msg, "runtime returned %d", rc);
    orbis_mark(msg);
    for (;;) sleep(1);
}

int main(int, char **)
{
    mkdir("/data/recompdev", 0777);
    mkdir(DATA, 0777);
    mkdir(DATA "/saves", 0777);
    unlink(DATA "/boot.txt");

    /* stdout/stderr -> log file, see orbis_fixes.c */
    int fd = open(DATA "/log.txt", O_WRONLY | O_CREAT | O_TRUNC, 0666);
    orbis_log_fd = fd;
    setvbuf(stdout, nullptr, _IONBF, 0);
    setvbuf(stderr, nullptr, _IONBF, 0);
    orbis_mark(fd >= 0 ? "main reached, log open" : "main reached, log FAILED");
    std::set_terminate(on_terminate);
    atexit(on_exit_called);

    set_time_zone();
    install_files();
    chdir(DATA);
    /* no /tmp on the console: std::filesystem::temp_directory_path reads TMPDIR */
    mkdir(DATA "/tmp", 0777);
    setenv("TMPDIR", DATA "/tmp", 1);
    setenv("HOME", DATA, 1);
    setenv("PSX_INTERNAL_RESOLUTION", "native", 1);
    setenv("PSX_SUPERSAMPLE", "1.0", 1);
    /* skip the VSync wait loop instead of emulating every iteration */
    setenv("PSX_IDLE_SKIP", "1", 1);
    setenv("PSX_IDLE_SKIP_EXT", "1", 1);

    pthread_t hb;
    pthread_create(&hb, nullptr, heartbeat, nullptr);

    psx_fiber_convert_thread();
    psx_fiber_t f = psx_fiber_create(32u << 20, run_runtime, nullptr);
    if (!f) { orbis_mark("no memory for the runtime stack"); for (;;) sleep(1); }
    orbis_mark("starting runtime");
    psx_fiber_switch(f);
    for (;;) sleep(1);
}
