#include "../wsa/api.h"
API int inet_pton(int, const char *, void *);
API int InetPtonW(int, const W *, void *);
API const char *inet_ntop(int, const void *, char *, S);
API const W *InetNtopW(int, const void *, W *, S);

static int equal(const char *a, const char *b) {
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

static void check(const W *source, const char *expected, int id) {
    struct {
        B data[16];
        D pad;
    } wide, narrow;
    wide.pad = narrow.pad = 0x12345678;
    CHECK(InetPtonW(23, source, wide.data) == 1 && wide.pad == 0x12345678, id);
    CHECK(inet_pton(23, expected, narrow.data) == 1 && narrow.pad == 0x12345678, id + 1);
    for (unsigned i = 0; i < 16; i++)
        CHECK(wide.data[i] == narrow.data[i], id + 2);
    char output[47];
    W outputw[47];
    unsigned n = 1;
    while (expected[n - 1])
        n++;
    output[n] = 0x7f;
    outputw[n] = 0x1234;
    CHECK(inet_ntop(23, wide.data, output, n) == output && output[n] == 0x7f &&
              equal(output, expected),
          id + 3);
    CHECK(InetNtopW(23, narrow.data, outputw, n) == outputw && outputw[n] == 0x1234, id + 4);
    for (unsigned i = 0; i < n; i++)
        CHECK(outputw[i] == (B)expected[i], id + 5);
}

void start(void) {
    // Conversion is permitted without WSAStartup. No socket is opened.
    check(L"0:0:0:0:0:0:0:0", "::", 10);
    check(L"::0001", "::1", 20);
    check(L"2001:0DB8:0000:0000:0001:0000:0000:abcd", "2001:db8::1:0:0:abcd", 30);
    check(L"FFFF:FFFF:FFFF:FFFF:FFFF:FFFF:255.255.255.255",
          "ffff:ffff:ffff:ffff:ffff:ffff:ffff:ffff", 40);
    check(L"::FFFF:C000:201", "::ffff:192.0.2.1", 50);
    check(L"1::", "1::", 60);
    check(L"2001:db8:0:0:0:1:192.0.2.1", "2001:db8::1:c000:201", 70);
    B bytes[16];
    CHECK(inet_pton(23, "2001:db8::5", bytes) == 1, 80);
    CHECK(bytes[0] == 0x20 && bytes[1] == 1 && bytes[2] == 0xd && bytes[3] == 0xb8 &&
              bytes[15] == 5,
          81);
    for (int i = 4; i < 15; ++i)
        CHECK(!bytes[i], 82);
    W shortText[12];
    CHECK(!InetNtopW(23, bytes, shortText, 11), 83);
    int small = WSAGetLastError();
    // Windows Server 2025 returns WSAEINVAL for this exact one-short case.
    CHECK(small == 10022, small == 87 ? 84 : 85);
    char narrow[12];
    CHECK(!inet_ntop(23, bytes, narrow, 11) && WSAGetLastError() == 10022, 90);
    CHECK(inet_ntop(23, bytes, narrow, 12) == narrow && equal(narrow, "2001:db8::5"), 91);
    CHECK(inet_pton(23, "1::2::3", bytes) == 0, 86);
    CHECK(!InetPtonW(23, L"::ffff:256.0.0.1", bytes), 87);
    CHECK(!InetPtonW(23, L"1:2:3:4:5:6:7:8:9", bytes), 88);
    CHECK(inet_pton(42, "::", bytes) == -1 && WSAGetLastError() == 10047, 89);
    ExitProcess(0);
}
