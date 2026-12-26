#include "../localeid/api.h"
static void resolve(const W *name, int cap) {
    reset();
    record(ResolveLocaleName(name, data.w, cap), 4);
}
void start(void) {
    resolve(L"ja", 85);
    resolve(L"JA-jP", 85);
    resolve(L"ja-JP", 6);
    resolve(L"ja-JP", 5);
    resolve(L"ja-JP", 0);
    resolve(L"ja-JP-x-inchiki", 85);
    resolve(L"ja-Jpan-JP", 85);
    resolve(L"ja-JP-abc", 85);
    resolve(L"ja-Jpan", 85);
    resolve(L"ja_JP", 85);
    resolve(L"en", 85);
    resolve(L"en-US", 85);
    resolve(L"", 85);
    resolve(L"!!?", 85);
    resolve(L"not-a-real-lang-123", 85);
    done();
}
