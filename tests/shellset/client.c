// Write the public folder identifiers in canonical order, independent of
// guest ABI byte order. Record only HRESULT and path relationships.
#include "../shellpath/api.h"
static const struct {
    const char *key;
    U legacy;
} query[] = {
    {"5E6C858F-0E22-4760-9AFE-EA3317B67173", 40}, {"B4BFCC3A-DB2C-424C-B029-7FE99A87C641", 16},
    {"FDD39AD0-238F-46AF-ADB4-6C85480369C7", 5},  {"374DE290-123F-4565-9164-39C4925E467B", 0},
    {"1777F761-68AD-4D8A-87BD-30B759FA33DD", 6},  {"3EB685DB-65F9-4CF6-A03A-E3EF65729F3D", 26},
    {"F1B32785-6FBA-4FCF-9D55-7B8E7F157091", 28}, {"A520A1A4-1780-4FF6-BD18-167343C5AF16", 0},
    {"4BD8D571-6D19-48D3-BE97-422220080E43", 13}, {"18989B1D-99B5-455B-841C-AB7C74E4DDFC", 14},
    {"33E28130-4E1E-4676-835A-98395C3BC3BB", 39}, {"B7BEDE81-DF94-4682-A7D8-57A52620B86F", 0},
    {"56784854-C6CB-462B-8169-88E350ACB882", 0},  {"BFB9D5E0-C6A9-404C-B2B2-AE6DB6AF4968", 0},
    {"4C5C32FF-BB9D-43B0-B5B4-2D72E54EAAA4", 0},  {"AE50C081-EBD2-438A-8655-8A092E34987A", 8},
    {"8983036C-27C0-404B-8F08-102D10DCFD74", 9},  {"A63293E8-664E-48DB-A079-DF759E0509F7", 21},
    {"F38BF404-1D43-42F2-9305-67DE0B28FC23", 36}, {"1AC14E77-02E7-4E5D-B744-2EB1AE5198B7", 37},
};
static W text[261];
static U digits(const char *p, U n) {
    U value = 0;
    for (U i = 0; i < n; ++i) {
        U c = p[i];
        CHECK((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'), 1);
        value = value * 16 + (c <= '9' ? c - '0' : c - 'A' + 10);
    }
    return value;
}
void start(void) {
    for (U i = 0; i < COUNT(query); ++i) {
        const char *s = query[i].key;
        Folder id = {digits(s, 8), (W)digits(s + 9, 4), (W)digits(s + 14, 4), {0}};
        for (U j = 0; j < 8; ++j)
            id.tail[j] = digits(s + 19 + 2 * j + (j >= 2), 2);
        W *path = 0;
        note(SHGetKnownFolderPath(&id, NoVerify | Default, 0, &path));
        U n = path ? len(path) : 0;
        note(n && n < 260);
        note(n && n < 260 && path[n - 1] != '\\');
        U code = query[i].legacy;
        note(!code ||
             (!SHGetFolderPathW(0, code | NoVerify, 0, 1, text) && path && same(text, path)));
        CoTaskMemFree(path);
    }
    done();
}
