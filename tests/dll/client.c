__declspec(dllimport) unsigned combine(unsigned, unsigned);
__declspec(dllimport) __declspec(noreturn) void ExitProcess(unsigned);
void start(void) {
    ExitProcess(combine(31, 67));
}
