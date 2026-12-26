// Compare just the public user-mode translation entry point on Windows.
// No drivers are installed, opened or executed by this probe.
typedef unsigned U;
__declspec(dllimport) U RtlNtStatusToDosError(U);
__declspec(dllimport) __declspec(noreturn) void ExitProcess(U);
void start(void) {
    static const U pairs[][2] = {
        {0, 0},           {0x103, 997},     {0xc0000008, 6},    {0xc000000d, 87}, {0xc0000010, 1},
        {0xc0000011, 38}, {0xc0000022, 5},  {0xc0000023, 122},  {0xc0000034, 2},  {0xc0000035, 183},
        {0xc000003a, 3},  {0xc0000043, 32}, {0xc000009a, 1450}, {0xc00000bb, 50}};
    for (U i = 0; i < sizeof pairs / sizeof *pairs; i++) {
        U actual = RtlNtStatusToDosError(pairs[i][0]);
        if (actual != pairs[i][1])
            ExitProcess((i + 1) * 65536 + actual);
    }
    ExitProcess(0);
}
