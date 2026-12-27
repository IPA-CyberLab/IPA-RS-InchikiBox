// Exercise ordinary compiler-generated vector loops with two grayscale rows
// and per-pixel coverage. The final pixel takes the scalar path.
typedef unsigned U;
typedef unsigned char Byte;
typedef void *H;
#define API __declspec(dllimport)
API H GetStdHandle(U);
API int ReadFile(H, void *, U, U *, H);
API int WriteFile(H, const void *, U, U *, H);
API __declspec(noreturn) void ExitProcess(U);

enum { Count = 257, Planes = 9 };
static Byte row[3][Count], output[Planes][Count];
__attribute__((noinline)) static void render(void) {
  const Byte *a = row[0], *b = row[1], *mask = row[2];
  for (U i = 0; i < Count; i++)
    output[0][i] = a[i] < b[i] ? a[i] : b[i];
  for (U i = 0; i < Count; i++)
    output[1][i] = a[i] > b[i] ? a[i] : b[i];
  for (U i = 0; i < Count; i++)
    output[2][i] = (a[i] + b[i] + 1) >> 1;
  for (U i = 0; i < Count; i++) {
    U sum = a[i] + b[i];
    output[3][i] = sum > 255 ? 255 : sum;
  }
  for (U i = 0; i < Count; i++)
    output[4][i] = a[i] > b[i] ? a[i] - b[i] : 0;
  for (U i = 0; i < Count; i++)
    output[5][i] = a[i] > b[i] ? a[i] - b[i] : b[i] - a[i];
  for (U i = 0; i < Count; i++)
    output[6][i] = mask[i] & 128 ? a[i] : b[i];
  for (U i = 0; i < Count; i++) {
    // Round to nearest after division by 255.
    U value = mask[i] * a[i] + (255 - mask[i]) * b[i] + 128;
    output[7][i] = (value + (value >> 8)) >> 8;
  }
  for (U i = 0; i < Count; i++)
    output[8][i] = (77 * a[i] + 150 * b[i] + 29 * mask[i] + 128) >> 8;
}
void start(void) {
  H in = GetStdHandle(-10), out = GetStdHandle(-11);
  U size = 0, n;
  while (size < sizeof row) {
    if (!ReadFile(in, (Byte *)&row + size, sizeof row - size, &n, 0) || !n ||
        n > sizeof row - size)
      ExitProcess(1);
    size += n;
  }
  render();
  if (!WriteFile(out, output, sizeof output, &n, 0) || n != sizeof output)
    ExitProcess(2);
  ExitProcess(0);
}
