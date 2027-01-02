/* SPDX-License-Identifier: Apache-2.0 */
/* A small Windows program that the tests run under Wine. Each mode checks one
 * thing and reports through its output and exit status. */
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void say(const char *text)
{
    printf("%s\n", text);
    fflush(stdout);
}

static LRESULT CALLBACK on_message(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char line[64];
    switch (message) {
    case WM_KEYDOWN:
        snprintf(line, sizeof(line), "key %u", (unsigned)wparam);
        say(line);
        return 0;
    case WM_LBUTTONDOWN:
        say("click");
        return 0;
    case WM_QUERYENDSESSION:
        say("asked to end");
        return TRUE;
    case WM_CLOSE:
        say("closed");
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcA(window, message, wparam, lparam);
    }
}

static int show_window(void)
{
    WNDCLASSA class = {0};
    MSG message;
    HWND window;

    class.lpfnWndProc = on_message;
    class.hInstance = GetModuleHandleA(NULL);
    class.lpszClassName = "ProtonBSDProbe";
    if (!RegisterClassA(&class))
        return 10;
    window = CreateWindowExA(0, class.lpszClassName, "ProtonBSD probe",
                             WS_OVERLAPPEDWINDOW | WS_VISIBLE, 50, 50, 300, 200, NULL, NULL,
                             class.hInstance, NULL);
    if (!window)
        return 11;
    SetForegroundWindow(window);
    SetFocus(window);
    say("window ready");
    while (GetMessageA(&message, NULL, 0, 0) > 0)
        DispatchMessageA(&message);
    return 0;
}

/* Plays a tenth of a second and waits until the device has consumed it. */
static int play_sound(void)
{
    static short samples[4800];
    WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, 48000, 96000, 2, 16, 0};
    WAVEHDR header = {0};
    HWAVEOUT device;
    HANDLE done = CreateEventA(NULL, FALSE, FALSE, NULL);
    int waits;

    for (int i = 0; i < 4800; ++i)
        samples[i] = (short)((i / 50) % 2 ? 2000 : -2000);
    if (waveOutGetNumDevs() == 0)
        return 20;
    if (waveOutOpen(&device, WAVE_MAPPER, &format, (DWORD_PTR)done, 0, CALLBACK_EVENT))
        return 21;
    header.lpData = (char *)samples;
    header.dwBufferLength = sizeof(samples);
    if (waveOutPrepareHeader(device, &header, sizeof(header)) ||
        waveOutWrite(device, &header, sizeof(header)))
        return 22;
    for (waits = 0; waits < 100 && !(header.dwFlags & WHDR_DONE); ++waits)
        WaitForSingleObject(done, 100);
    if (!(header.dwFlags & WHDR_DONE))
        return 23;
    say("sound played");
    return 0;
}

/* Starts a copy of itself that outlives it, as game launchers do. */
static int start_child(const char *self, const char *file)
{
    char command[2 * MAX_PATH];
    STARTUPINFOA startup = {.cb = sizeof(startup)};
    PROCESS_INFORMATION process;

    snprintf(command, sizeof(command), "\"%s\" later \"%s\"", self, file);
    if (!CreateProcessA(NULL, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &process))
        return 30;
    return 3;
}

int main(int argc, char **argv)
{
    const char *mode = argc > 1 ? argv[1] : "";

    if (!strcmp(mode, "exit"))
        return atoi(argv[2]);
    if (!strcmp(mode, "show")) {
        for (int i = 2; i < argc; ++i)
            printf("argument [%s]\n", argv[i]);
        printf("PROBE=[%s]\n", getenv("PROBE") ? getenv("PROBE") : "");
        printf("bits %u\n", (unsigned)sizeof(void *) * 8);
        return GetFileAttributesA("marker.txt") == INVALID_FILE_ATTRIBUTES ? 1 : 0;
    }
    if (!strcmp(mode, "window"))
        return show_window();
    if (!strcmp(mode, "sound"))
        return play_sound();
    if (!strcmp(mode, "sleep")) {
        say("sleeping");
        Sleep(INFINITE);
    }
    if (!strcmp(mode, "launcher"))
        return start_child(argv[0], argv[2]);
    if (!strcmp(mode, "later")) {
        FILE *file;
        Sleep(1500);
        file = fopen(argv[2], "w");
        if (!file)
            return 31;
        fputs("done", file);
        return fclose(file);
    }
    say("usage: probe exit|show|window|sound|sleep|launcher");
    return 2;
}
