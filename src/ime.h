#include "kana.h"
enum {
    ImeStart = 0x10d,
    ImeEnd = 0x10e,
    ImeComposition = 0x10f,
    ImeNotify = 0x282,
    Character = 0x102,
    VirtualProcessKey = 0xe5,
    InputContext = 0x40001,
    ReadString = 1,
    ReadAttributesIme = 2,
    ReadClauses = 4,
    CompString = 8,
    CompAttributes = 16,
    CompClauses = 32,
    CursorPosition = 128,
    DeltaStart = 256,
    ResultRead = 512,
    ResultReadClauses = 1024,
    ResultString = 2048,
    ResultClauses = 4096,
    CompositionData = ReadString | ReadAttributesIme | ReadClauses | CompString | CompAttributes |
                      CompClauses | CursorPosition | DeltaStart,
    CommitData = ResultRead | ResultReadClauses | ResultString | ResultClauses,
    ChangedChoices = 3,
    ClosedChoices = 4,
    OpenedChoices = 5,
    ChangedMode = 6,
    ChangedOpen = 8,
    ModeHiragana = 0x19,
    ModeKatakana = 0x1b
};
typedef struct {
    u32 style;
    int x, y, left, top, right, bottom;
} ImeForm;
static struct {
    ImeForm form, candidate;
    unsigned refs, key, raw, prefix, variant, delta, mode;
    u64 target, key_window, result_window;
    int open, visible, initialized;
    char roman[KanaLimit];
    KanaPhrase composition, result;
} ime;
#include "immdata.h"
// One default input context for this UI thread, with composition and key
// delivery tied to the HWND that started them.
static u64 ime_window(void) {
    if (local_window(ime.target))
        return ime.target;
    return window.focused ? window.focused : window.hwnd;
}
static unsigned ime_virtual_key(u64 hwnd, unsigned key) {
    ime.key_window = hwnd;
    ime.key = 0;
    if (ime.open && ime.mode &&
        ((key >= 'A' && key <= 'Z') || key == 0xbd || key == 0xbc || key == 0xbe ||
         (ime.raw &&
          (key == 8 || key == 13 || key == 27 || key == 32 || key == 0x75 || key == 0x76)) ||
         (ime.composition.converted && (key == 0x25 || key == 0x27)))) {
        ime.key = key;
        return VirtualProcessKey;
    }
    return key;
}
static int ime_room(unsigned n) {
    _Static_assert(UiPostLimit >= KanaLimit + 2, "IME result plus end and close messages");
    return (n <= UiPostLimit && queues[window.owner].count <= UiPostLimit - n) || error(1816);
}
static int ime_notice(unsigned code) {
    return post(ime_window(), ImeNotify, code, code <= OpenedChoices);
}
static void ime_close_list(void) {
    if (ime.visible) {
        ime.visible = 0;
        ime_notice(ClosedChoices);
    }
}
// The prefix is a reading supplied by the application. The remainder
// holds actual roman keystrokes. One shared budget bounds the two.
static void ime_render(int final) {
    if (!ime.prefix) {
        kana_phrase(&ime.composition, ime.roman, ime.raw, final, ime.variant);
        return;
    }
    unsigned n = kana_reading(ime.roman + ime.prefix, ime.raw - ime.prefix,
                              ime.composition.reading + ime.prefix, final);
    kana_clauses(&ime.composition, ime.prefix + n, ime.variant);
}
static int ime_end(int commit) {
    if (!ime.raw)
        return error(87);
    if (!ime_room(2 + ime.visible))
        return 0;
    ime_close_list();
    ime.result_window = commit ? ime_window() : 0;
    if (commit) {
        // Preserve an explicitly supplied display string when no
        // roman tail needs to be finalized.
        if (!ime.composition.converted && ime.raw > ime.prefix)
            ime_render(1);
        ime.result = ime.composition;
    } else
        memset(&ime.result, 0, sizeof ime.result);
    memset(&ime.composition, 0, sizeof ime.composition);
    ime.raw = ime.prefix = ime.variant = ime.delta = 0;
    post(ime_window(), ImeComposition, 0, commit ? CommitData : 0);
    return post(ime_window(), ImeEnd, 0, 0);
}
static void ime_initialize(u64 hwnd) {
    if (!ime.initialized) {
        ime.initialized = 1;
        ime.mode = ModeHiragana;
    }
    if (!ime.raw && !ime.key)
        ime.target = hwnd;
}
static int ime_set_open(int next) {
    if (next == ime.open)
        return 1;
    if (!ime_room(1 + (ime.raw ? 2 + ime.visible : 0)))
        return 0;
    if (!next && ime.raw && !ime_end(0))
        return 0;
    ime.open = next;
    return ime_notice(ChangedOpen);
}
// Only a real input record can request a language change. Keep application
// messages and translated characters separate from this keyboard action.
static int ime_toggle_key(u64 hwnd, unsigned key) {
    enum { ImeOnKey = 0x16, KanjiKey = 0x19, ImeOffKey = 0x1a };
    if (key != KanjiKey && key != ImeOnKey && key != ImeOffKey)
        return 0;
    ime_initialize(hwnd);
    if (!ime_set_open(key == KanjiKey ? !ime.open : key == ImeOnKey))
        fail("IME switch failed", last_error);
    return 1;
}
static int ime_update(const KanaPhrase *old) {
    const KanaPhrase *p = &ime.composition;
    unsigned k = 0;
    while (k < old->to[old->count] && k < p->to[p->count] && old->text[k] == p->text[k])
        k++;
    ime.delta = k;
    if (p->converted) {
        ime_notice(ime.visible ? ChangedChoices : OpenedChoices);
        ime.visible = 1;
    } else
        ime_close_list();
    return post(ime_window(), ImeComposition, 0, CompositionData);
}
#include "immset.h"
static int ime_select(unsigned index, int advance) {
    if (!ime.composition.converted || (!advance && !ime.visible))
        return error(87);
    KanaCandidates list;
    KanaPhrase *p = &ime.composition;
    kana_candidates(p, &list);
    if (!list.count)
        return error(87);
    if (advance)
        index = (list.selected + 1) % list.count;
    if (index >= list.count)
        return error(87);
    if (!ime_room(2))
        return 0;
    KanaPhrase old = *p;
    p->choice[p->target] = list.choice[index];
    kana_render(p);
    return ime_update(&old);
}
static int ime_keystroke(unsigned key) {
    if (key == 13 || key == 27)
        return ime_end(key == 13);
    if (!ime.raw && (key == 32 || key == 8 || key == 0x75 || key == 0x76))
        return error(87);
    if (!ime_room(2))
        return 0;
    KanaPhrase old = ime.composition;
    unsigned plain = ime.mode == ModeKatakana ? 2 : 0;
    if (key == 0x25 || key == 0x27) {
        if (!old.converted)
            return error(87);
        unsigned step = key == 0x25 ? old.count - 1 : 1;
        ime.composition.target = (old.target + step) % old.count;
        return ime_update(&old);
    }
    if (key == 32 && old.converted)
        return ime_select(0, 1);
    if (key == 32 || key == 0x75 || key == 0x76)
        ime.variant = key == 32 ? 1 : key == 0x76 ? 2 : 0;
    else if (key == 8) {
        if (old.converted || ime.variant != plain)
            ime.variant = plain;
        else if (ime.raw == 1)
            return ime_end(0);
        else if (--ime.raw < ime.prefix)
            ime.prefix = ime.raw;
    } else {
        if (ime.raw == KanaLimit)
            return error(122);
        if (!ime.raw)
            post(ime_window(), ImeStart, 0, 0);
        ime.variant = plain;
        ime.roman[ime.raw++] = key == 0xbd ? '-' : key == 0xbc ? ',' : key == 0xbe ? '.' : key + 32;
    }
    ime.result_window = 0;
    ime.result.count = 0;
    ime.result.from[0] = ime.result.to[0] = 0;
    ime_render(ime.variant == 1 || key == 0x76);
    return ime_update(&old);
}
static u64 post_translation(u64 hwnd, u32 msg, u64 key, u64 detail) {
    int value = key_character(key, queues[running].keys);
    // Key-down is consumed even when there is no character (e.g. F2).
    if (value == NoKeyChar)
        return 1;
    if (value == UnsupportedKeyChar)
        fail("unmapped virtual key", key);
    return post(hwnd, msg == WmSysKeyDown ? WmSysChar : Character, value, detail);
}
static u64 translate_message(u64 ptr) {
    access_at(ptr, 48, R);
    u32 msg = load(ptr + 8, 4);
    if (msg == WmKeyUp || msg == WmSysKeyUp) {
        // The transition bit distinguishes a release. A synthesized
        // message can carry a make code even with a WM_KEYUP id.
        if (load(ptr + 24, 4) & 0x80000000u)
            return 1;
        msg = msg == WmKeyUp ? WmKeyDown : WmSysKeyDown;
    }
    if (msg != WmKeyDown && msg != WmSysKeyDown)
        return 0;
    u64 hwnd = load(ptr, 8), key = load(ptr + 16, 8), detail = load(ptr + 24, 8);
    if (!local_window(hwnd))
        return error(1400);
    if (key == VirtualProcessKey) {
        if (hwnd != ime.key_window || (ime.raw && hwnd != ime_window()))
            return error(87);
        if (!ime.key || !ime.open)
            return error(87);
        ime.target = hwnd;
        unsigned original = ime.key;
        ime.key = 0;
        return ime_keystroke(original);
    }
    return post_translation(hwnd, msg, key, detail);
}
#include "immform.h"
static u64 ime_api(unsigned id, const u64 *a) {
    if (id == ApiImmIsIME || id == ApiImmGetDescriptionA || id == ApiImmGetDescriptionW ||
        id == ApiImmGetProperty)
        return ime_information(id, a);
    if (id == ApiImmGetContext || id == ApiImmReleaseContext || id == ApiImmGetVirtualKey) {
        GuestWindow *w = local_window(a[0]);
        if (!w || w->owner != running)
            return error(1400);
        if (id == ApiImmGetVirtualKey)
            return ime.key && ime.key_window == w->hwnd ? ime.key : VirtualProcessKey;
        if (id == ApiImmGetContext) {
            if (ime.refs == 256)
                return error(1816);
            ime_initialize(w->hwnd);
            w->ime_refs++;
            ime.refs++;
            return InputContext;
        }
        if (!w->ime_refs || !ime.refs || a[1] != InputContext)
            return error(InvalidHandle);
        w->ime_refs--;
        ime.refs--;
        return 1;
    }
    if (!window.hwnd || window.owner != running || a[0] != InputContext || !ime.refs) {
        error(InvalidHandle);
        return id == ApiImmGetCompositionStringW || id == ApiImmGetCompositionStringA ? 0xfffffffeu
                                                                                      : 0;
    }
    switch (id) {
    case ApiImmGetCompositionWindow:
    case ApiImmSetCompositionWindow:
    case ApiImmGetCandidateWindow:
    case ApiImmSetCandidateWindow:
        return ime_form(id, a);
    case ApiImmSetOpenStatus:
        return ime_set_open(!!(u32)a[1]);
    case ApiImmGetOpenStatus:
        return ime.open;
    case ApiImmGetConversionStatus:
        if (!a[1] && !a[2])
            return error(87);
        if (a[1])
            save(a[1], 4, ime.mode);
        if (a[2])
            save(a[2], 4, 0); // No sentence prediction or learning.
        return 1;
    case ApiImmSetConversionStatus: {
        unsigned mode = a[1];
        if ((u32)a[2] || (mode && mode != ModeHiragana && mode != ModeKatakana))
            return error(50);
        if (mode == ime.mode)
            return 1;
        if (ime.raw)
            return error(170);
        if (!ime_room(1))
            return 0;
        ime.mode = mode;
        return ime_notice(ChangedMode);
    }
    case ApiImmNotifyIME:
        if ((u32)a[1] == 0x12)
            return (u32)a[2] ? error(87) : ime_select(a[3], 0);
        if ((u32)a[1] == 0x10 || (u32)a[1] == 0x11) {
            int next = (u32)a[1] == 0x10;
            if ((u32)a[2] || !ime.composition.converted || next == ime.visible)
                return error(87);
            if (!ime_room(1))
                return 0;
            ime.visible = next;
            return ime_notice(next ? OpenedChoices : ClosedChoices);
        }
        if ((u32)a[1] != 0x15 || (u32)a[3])
            return error(50);
        switch ((u32)a[2]) {
        case 1:
            return ime_end(1);
        case 2:
            return ime_keystroke(32);
        case 3:
            return ime_keystroke(0x75);
        case 4:
            return ime_end(0);
        default:
            return error(50);
        }
    case ApiImmSetCompositionStringA:
    case ApiImmSetCompositionStringW:
        return ime_set_string(a, id == ApiImmSetCompositionStringA);
    case ApiImmGetCompositionStringA:
    case ApiImmGetCompositionStringW:
        return ime_data(a, id == ApiImmGetCompositionStringA);
    case ApiImmGetCandidateListW:
    case ApiImmGetCandidateListA:
    case ApiImmGetCandidateListCountW:
    case ApiImmGetCandidateListCountA:
        return ime_list(a, id == ApiImmGetCandidateListA || id == ApiImmGetCandidateListCountA,
                        id == ApiImmGetCandidateListCountW || id == ApiImmGetCandidateListCountA);
    default:
        fail("unsupported IMM32 operation", id);
    }
}

// The private IME has already updated its composition when the
// notification reaches the window. If the application delegates
// committed text to DefWindowProc, deliver each unit through its
// window procedure, which may consume it or defer to WM_CHAR.
static u64 ime_default(GuestWindow *w, const u64 *a) {
    u64 hwnd = w->hwnd;
    if (w->owner != running)
        return error(5);
    if ((u32)a[1] == ImeCharacter) {
        if (a[2] > 0xffff)
            return error(1113);
        post(hwnd, Character, a[2], 1);
        return 0;
    }
    if ((u32)a[3] & ~(CompositionData | CommitData))
        return error(50);
    if (!(a[3] & ResultString))
        return 0;
    if (ime.result_window != hwnd)
        return error(87);
    unsigned n = ime.result.to[ime.result.count];
    if (!ime_room(n))
        return 0;
    u16 result[KanaLimit];
    memcpy(result, ime.result.text, 2 * n);
    // A nested callback can start another composition, swap the
    // window procedure, or destroy the original target.
    ime.result_window = 0;
    for (unsigned i = 0; i < n && w->hwnd == hwnd; i++)
        call_target(w, ImeCharacter, result[i], 1);
    return 0;
}
static void release_ime(GuestWindow *w) {
    if (w->ime_refs > ime.refs)
        fail("input context reference count", w->hwnd);
    ime.refs -= w->ime_refs;
    w->ime_refs = 0;
    if (ime.result_window == w->hwnd)
        ime.result_window = 0;
    if (ime.key_window == w->hwnd)
        ime.key_window = ime.key = 0;
    if (ime.target == w->hwnd) {
        ime.target = ime.raw = ime.prefix = ime.variant = ime.delta = ime.visible = 0;
        memset(&ime.composition, 0, sizeof ime.composition);
        memset(&ime.result, 0, sizeof ime.result);
    }
}
