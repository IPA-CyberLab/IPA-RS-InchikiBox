// A small subset of the Windows COM and shell ABI for the home window.
// Only the three local links belonging to this desktop are editable.
#include "linkapi.h"
static const W *const programs[] = {0, LINK_ROOT L"Paper.exe", LINK_ROOT L"Abacus.exe",
                                    LINK_ROOT L"Month.exe"};
static const W *const files[] = {0, LINK_ROOT L"メモ帳.lnk", LINK_ROOT L"電卓.lnk",
                                 LINK_ROOT L"カレンダー.lnk"};
enum { NameLimit = 7 };
static W captions[4][NameLimit + 1];
static int broken[4];

static int same_string(const W *a, const W *b) {
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}
static int valid_caption(const W *s) {
    int visible = 0;
    for (unsigned i = 0; s[i]; i++) {
        if (i == NameLimit || s[i] < 32 || s[i] == 127)
            return 0;
        if (s[i] != ' ' && s[i] != 0x3000)
            visible = 1;
        if (s[i] >= 0xd800 && s[i] < 0xe000) {
            if (s[i] >= 0xdc00 || i + 1 == NameLimit || s[i + 1] < 0xdc00 || s[i + 1] >= 0xe000)
                return 0;
            i++;
        }
    }
    return visible;
}
static int read_card(DeskLink *link, int item, W *caption) {
    W text[260];
    int show;
    return !link->v->path(link, text, 260, 0, 4) && same_string(text, programs[item]) &&
           !link->v->arguments(link, text, 260) && !*text && !link->v->folder(link, text, 260) &&
           !*text && !link->v->show(link, &show) && show == 1 &&
           !link->v->description(link, caption, 260) && valid_caption(caption);
}
// New desktops and older volumes containing only a memo have no links.
// A failed lookup for any reason except FILE_NOT_FOUND never overwrites a file.
static int card(int item, int initialize, const W *change) {
    static const DeskId cls = {0x21401, 0x46000000000000c0ull},
                        wide_id = {0x214f9, 0x46000000000000c0ull},
                        file_id = {0x10b, 0x46000000000000c0ull};
    DeskLink *link;
    DeskFile *file;
    if (CoCreateInstance(&cls, 0, 1, &wide_id, &link))
        return 0;
    int ok = 0;
    if (!link->v->query(link, &file_id, &file)) {
        W caption[260];
        U result = file->v->load(file, files[item], 0);
        int fresh = result == 0x80070002 && initialize;
        if (fresh) {
            ok = !link->v->set_path(link, programs[item]);
            change = label[item];
        } else if (!result)
            ok = read_card(link, item, caption);
        if (ok && change) {
            ok = valid_caption(change) && !link->v->set_description(link, change) &&
                 !file->v->save(file, fresh ? files[item] : 0, 1) && !file->v->complete(file, 0) &&
                 !file->v->load(file, files[item], 0) && read_card(link, item, caption) &&
                 same_string(caption, change);
        }
        if (ok)
            for (unsigned i = 0; i <= NameLimit; i++) {
                captions[item][i] = caption[i];
                if (!caption[i])
                    break;
            }
        file->v->release(file);
    }
    link->v->release(link);
    return ok;
}
static H launch_card(int item) {
    DeskOpen request = {.size = sizeof request, .mask = 0x540, .file = files[item], .show = 1};
    if (!card(item, 0, 0) || !ShellExecuteExW(&request))
        return 0;
    CHECK((Word)request.instance > 32 && request.process && GetProcessId(request.process) &&
              GetProcessId(request.process) != GetCurrentProcessId(),
          22);
    return request.process;
}
