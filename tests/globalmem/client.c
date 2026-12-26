typedef unsigned U;
typedef unsigned char B;
typedef unsigned long long N;
typedef void *H;
#define API __declspec(dllimport)
API H GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, H);
API __declspec(noreturn) void ExitProcess(U);
API U GetLastError(void);
API void SetLastError(U);
#define DECLARE(F)                                                             \
  API H F##Alloc(U, N);                                                        \
  API H F##ReAlloc(H, N, U);                                                   \
  API H F##Lock(H);                                                            \
  API int F##Unlock(H);                                                        \
  API U F##Flags(H);                                                           \
  API N F##Size(H);                                                            \
  API H F##Handle(H);                                                          \
  API H F##Free(H)
DECLARE(Local);
DECLARE(Global);
#define MEM(op, ...) (local ? Local##op(__VA_ARGS__) : Global##op(__VA_ARGS__))
static U record[96], used;
static void note(U n) {
  if (used >= 95)
    ExitProcess(96);
  record[used++] = n;
}
static void probe(int local) {
  H h = MEM(Alloc, 64, 29);
  if (!h)
    ExitProcess(10);
  SetLastError(60);
  B *p = MEM(Lock, h);
  note(p == h);
  if (!p)
    ExitProcess(11);
  note(p[28]);
  note(MEM(Flags, h));
  note(MEM(Size, h));
  note(MEM(Handle, p) == h);
  note(!!MEM(Unlock, h));
  note(GetLastError());
  p[28] = 79;
  h = MEM(ReAlloc, h, 3502, 66);
  if (!h)
    ExitProcess(12);
  p = MEM(Lock, h);
  if (!p)
    ExitProcess(13);
  note(h == p);
  note(MEM(Flags, h));
  note(MEM(Size, h));
  note(p[28]);
  note(p[3501]);
  note(!!MEM(Unlock, h));
  note(!MEM(Free, h));
  h = MEM(Alloc, 66, 27);
  if (!h)
    ExitProcess(14);
  note(MEM(Flags, h));
  p = MEM(Lock, h);
  if (!p)
    ExitProcess(15);
  note(p != h);
  note(p[0] + p[26]);
  note(MEM(Flags, h));
  note(MEM(Size, h));
  note(MEM(Lock, h) == p);
  note(MEM(Flags, h));
  note(MEM(Handle, p) == h);
  p[2] = 13;
  SetLastError(60);
  note(!!MEM(Unlock, h));
  note(GetLastError());
  note(!!MEM(Unlock, h));
  note(GetLastError());
  note(!!MEM(Unlock, h));
  note(GetLastError());
  H old = h;
  h = MEM(ReAlloc, h, 1901, 66);
  if (!h)
    ExitProcess(16);
  note(h == old);
  note(MEM(Size, h));
  p = MEM(Lock, h);
  if (!p)
    ExitProcess(17);
  note(p[2]);
  note(p[1900]);
  note(MEM(Flags, h));
  note(!!MEM(Unlock, h));
  h = MEM(ReAlloc, h, 0, 2);
  if (!h)
    ExitProcess(18);
  note(MEM(Flags, h));
  note(MEM(Size, h));
  SetLastError(60);
  note(!MEM(Lock, h));
  note(GetLastError());
  h = MEM(ReAlloc, h, 23, 66);
  if (!h)
    ExitProcess(19);
  note(MEM(Flags, h));
  note(MEM(Size, h));
  p = MEM(Lock, h);
  if (!p)
    ExitProcess(20);
  note(p[0] + p[22]);
  note(!!MEM(Unlock, h));
  note(!MEM(Free, h));
  h = MEM(Alloc, 2, 0);
  if (!h)
    ExitProcess(21);
  note(MEM(Flags, h));
  note(MEM(Size, h));
  note(!MEM(Free, h));
}
void start(void) {
  probe(1);
  probe(0);
  record[95] = used;
  U n;
  ExitProcess(WriteFile(GetStdHandle(-11), record, sizeof record, &n, 0) &&
                      n == sizeof record
                  ? 0
                  : 99);
}
