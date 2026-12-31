// Encode only the results of fixed, synthetic lexical operations.
// Hyphens stand for backslashes, underscores for spaces, ! for HRESULT.
#include "../pathslots/output.h"
API D PathCchCanonicalize(W *, Q, const W *);
API D PathCchCanonicalizeEx(W *, Q, const W *, D);
API D PathCchCombineEx(W *, Q, const W *, const W *, D);
static W word[96];
static const struct {
  const W *input;
  D flags;
} examples[] = {
    {L"\\\\?\\D:\\box\\x", 0},
    {L"\\\\?\\D:\\box\\x", 3},
    {L"\\\\?\\UNC\\n\\s\\x", 0},
    {L"\\\\?\\UNC\\n\\s\\x", 3},
    {L"\\\\?\\D:\\x..", 0},
    {L"\\\\?\\D:\\x..", 8},
    {L"\\\\?\\D:\\x..", 16},
    {L"D:\\a..", 16},
    {L"\\\\n\\s\\a..", 16},
    {L"a", 16},
    {L"C:", 0},
    {L"C:one", 0},
    {L"C:\\..", 0},
    {L"..", 0},
    {L".", 0},
    {L"a\\.", 0},
    {L".\\a", 0},
    {L"b\\a\\..", 0},
    {L"a\\..\\b", 0},
    {L"..\\..\\b", 0},
    {L"a\\\\b", 0},
    {L"a\\\\\\b\\", 0},
    {L"D:\\a\\..\\..\\b", 0},
    {L"D:\\a\\.\\b", 0},
    {L"\\\\n\\s\\..\\x", 0},
    {L"\\\\n\\s\\a\\..", 0},
    {L"D:\\a. ", 0},
    {L"D:\\a .", 0},
    {L"D:\\a \\b ", 0},
    {L"a...", 0},
    {L"a...", 8},
    {L".\\a..", 32},
    {L"*..", 0},
    {L"a\\..", 32},
    {L"\\", 16},
};
static void write_word(D status) {
  if (pos)
    append("/");
  if (status) {
    append("!");
    number(status);
    return;
  }
  append("0");
  for (D i = 0; i < sizeof word / sizeof word[0]; ++i) {
    W c = word[i];
    if (!c)
      return;
    CHECK(c == '.' || c == '?' || c == '*' || c == ':' || c == ' ' ||
              c == '\\' || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'),
          42);
    char letter[2] = {(char)(c == '\\' ? '-' : c == ' ' ? '_' : c), 0};
    append(letter);
  }
  ExitProcess(43);
}
void start(void) {
  for (D i = 0; i < sizeof examples / sizeof examples[0]; ++i) {
    D flags = examples[i].flags;
    const W *p = examples[i].input;
    write_word(flags ? PathCchCanonicalizeEx(word, 96, p, flags)
                     : PathCchCanonicalize(word, 96, p));
  }
  write_word(PathCchCombineEx(word, 96, L"D:\\base", L"C:rel", 0));
  write_word(PathCchCombineEx(word, 96, L"relative", L"\\child", 0));
  write_word(PathCchCombineEx(word, 96, L"D:\\base", L"", 0));
  write_word(PathCchCombineEx(word, 96, L"D:\\base", L"..", 0));
  write_word(PathCchCombineEx(word, 96, L"\\\\n\\s\\base", L"\\child", 0));
  finish(0);
}
