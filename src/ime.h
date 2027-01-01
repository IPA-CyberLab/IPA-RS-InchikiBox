#include "kana.h"
#include "logfont.h"
enum {
    ImeStart = 0x10d,
    ImeEnd = 0x10e,
    ImeComposition = 0x10f,
    ImeSetContext = 0x281,
    ImeNotify = 0x282,
    ImeShowAll = 0xc000000f,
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
    ChangedFont = 10,
    ModeHiragana = 0x19,
    ModeKatakana = 0x1b
};
typedef struct {
    u32 style;
    int x, y, left, top, right, bottom;
} ImeForm;
typedef struct {
    unsigned owner, slot, attached, enumerating;
    u32 handle;
    ImeForm form, candidate;
    LogicalFont font;
    unsigned refs, key, raw, prefix, variant, delta, mode;
    u64 target, key_window, result_window;
    int open, visible;
    char roman[KanaLimit];
    KanaPhrase composition, result;
} ImeState;
#include "immcontext.h"
#include "immdata.h"
static unsigned ime_virtual_key(u64 hwnd, unsigned key) {
    ImeState *ic = ime_for_window(local_window(hwnd));
    if (!ic || ime_suspended(ic))
        return key;
    ic->key_window = hwnd;
    ic->key = 0;
    if (ic->open && ic->mode &&
        ((key >= 'A' && key <= 'Z') || key == 0xbd || key == 0xbc || key == 0xbe ||
         (ic->raw &&
          (key == 8 || key == 13 || key == 27 || key == 32 || key == 0x75 || key == 0x76)) ||
         (ic->composition.converted && (key == 0x25 || key == 0x27)))) {
        ic->key = key;
        return VirtualProcessKey;
    }
    return key;
}
static int ime_room(unsigned n) {
    _Static_assert(UiPostLimit >= KanaLimit + 2, "IME result plus end and close messages");
    return (n <= UiPostLimit && queues[window.owner].count <= UiPostLimit - n) || error(1816);
}
static int ime_notice(ImeState *ic, unsigned code) {
    u64 hwnd = ime_window(ic);
    return !hwnd || post(hwnd, ImeNotify, code, code <= OpenedChoices);
}
static void ime_close_list(ImeState *ic) {
    if (ic->visible) {
        ic->visible = 0;
        ime_notice(ic, ClosedChoices);
    }
}
// The prefix is a reading supplied by the application. The remainder
// holds actual roman keystrokes. One shared budget bounds the two.
static void ime_render(ImeState *ic, int final) {
    if (!ic->prefix) {
        kana_phrase(&ic->composition, ic->roman, ic->raw, final, ic->variant);
        return;
    }
    unsigned n = kana_reading(ic->roman + ic->prefix, ic->raw - ic->prefix,
                              ic->composition.reading + ic->prefix, final);
    kana_clauses(&ic->composition, ic->prefix + n, ic->variant);
}
static int ime_end(ImeState *ic, int commit) {
    if (!ic->raw)
        return error(87);
    if (!ime_room(2 + ic->visible))
        return 0;
    ime_close_list(ic);
    ic->result_window = commit ? ime_window(ic) : 0;
    if (commit) {
        // Preserve an explicitly supplied display string when no
        // roman tail needs to be finalized.
        if (!ic->composition.converted && ic->raw > ic->prefix)
            ime_render(ic, 1);
        ic->result = ic->composition;
    } else
        memset(&ic->result, 0, sizeof ic->result);
    memset(&ic->composition, 0, sizeof ic->composition);
    ic->raw = ic->prefix = ic->variant = ic->delta = 0;
    post(ime_window(ic), ImeComposition, 0, commit ? CommitData : 0);
    return post(ime_window(ic), ImeEnd, 0, 0);
}
static int ime_set_open(ImeState *ic, int next) {
    if (next == ic->open)
        return 1;
    if (ime_window(ic) && !ime_room(1 + (ic->raw ? 2 + ic->visible : 0)))
        return 0;
    if (!next && ic->raw && !ime_end(ic, 0))
        return 0;
    ic->open = next;
    return ime_notice(ic, ChangedOpen);
}
// Only a real input record can request a language change. Keep application
// messages and translated characters separate from this keyboard action.
static int ime_toggle_key(u64 hwnd, unsigned key) {
    enum { ImeOnKey = 0x16, KanjiKey = 0x19, ImeOffKey = 0x1a };
    if (key != KanjiKey && key != ImeOnKey && key != ImeOffKey)
        return 0;
    ImeState *ic = ime_for_window(local_window(hwnd));
    if (!ic || ime_suspended(ic))
        return 0;
    if (!ic->raw && !ic->key)
        ic->target = hwnd;
    if (!ime_set_open(ic, key == KanjiKey ? !ic->open : key == ImeOnKey))
        fail("IME switch failed", last_error);
    return 1;
}
static int ime_update(ImeState *ic, const KanaPhrase *old) {
    const KanaPhrase *p = &ic->composition;
    unsigned k = 0;
    while (k < old->to[old->count] && k < p->to[p->count] && old->text[k] == p->text[k])
        k++;
    ic->delta = k;
    if (p->converted) {
        ime_notice(ic, ic->visible ? ChangedChoices : OpenedChoices);
        ic->visible = 1;
    } else
        ime_close_list(ic);
    return post(ime_window(ic), ImeComposition, 0, CompositionData);
}
#include "immset.h"
static int ime_select(ImeState *ic, unsigned index, int advance) {
    if (!ic->composition.converted || (!advance && !ic->visible))
        return error(87);
    KanaCandidates list;
    KanaPhrase *p = &ic->composition;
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
    return ime_update(ic, &old);
}
static int ime_keystroke(ImeState *ic, unsigned key) {
    if (key == 13 || key == 27)
        return ime_end(ic, key == 13);
    if (!ic->raw && (key == 32 || key == 8 || key == 0x75 || key == 0x76))
        return error(87);
    if (!ime_room(2))
        return 0;
    KanaPhrase old = ic->composition;
    unsigned plain = ic->mode == ModeKatakana ? 2 : 0;
    if (key == 0x25 || key == 0x27) {
        if (!old.converted)
            return error(87);
        unsigned step = key == 0x25 ? old.count - 1 : 1;
        ic->composition.target = (old.target + step) % old.count;
        return ime_update(ic, &old);
    }
    if (key == 32 && old.converted)
        return ime_select(ic, 0, 1);
    if (key == 32 || key == 0x75 || key == 0x76)
        ic->variant = key == 32 ? 1 : key == 0x76 ? 2 : 0;
    else if (key == 8) {
        if (old.converted || ic->variant != plain)
            ic->variant = plain;
        else if (ic->raw == 1)
            return ime_end(ic, 0);
        else if (--ic->raw < ic->prefix)
            ic->prefix = ic->raw;
    } else {
        if (ic->raw == KanaLimit)
            return error(122);
        if (!ic->raw)
            post(ime_window(ic), ImeStart, 0, 0);
        ic->variant = plain;
        ic->roman[ic->raw++] = key == 0xbd ? '-' : key == 0xbc ? ',' : key == 0xbe ? '.' : key + 32;
    }
    ic->result_window = 0;
    ic->result.count = 0;
    ic->result.from[0] = ic->result.to[0] = 0;
    ime_render(ic, ic->variant == 1 || key == 0x76);
    return ime_update(ic, &old);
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
    GuestWindow *target = local_window(hwnd);
    if (!target)
        return error(1400);
    if (key == VirtualProcessKey) {
        if (target->owner != running)
            return error(5);
        ImeState *ic = ime_for_window(target);
        if (!ic || hwnd != ic->key_window || (ic->raw && hwnd != ime_window(ic)))
            return error(87);
        if (!ic->key || !ic->open)
            return error(87);
        ic->target = hwnd;
        unsigned original = ic->key;
        ic->key = 0;
        return ime_keystroke(ic, original);
    }
    return post_translation(hwnd, msg, key, detail);
}
#include "immform.h"
static u64 ime_api(unsigned id, const u64 *a) {
    if (id == ApiImmIsIME || id == ApiImmGetDescriptionA || id == ApiImmGetDescriptionW ||
        id == ApiImmGetProperty)
        return ime_information(id, a);
    if (id == ApiImmEnumInputContext)
        return ime_enumerate(a[0], a[1], a[2]);
    if (id == ApiImmDisableIME)
        return ime_disable(a[0]);
    if (id == ApiImmCreateContext)
        return ime_create();
    if (id == ApiImmDestroyContext)
        return ime_destroy(a[0]);
    if (id == ApiImmGetContext || id == ApiImmReleaseContext || id == ApiImmGetVirtualKey ||
        id == ApiImmAssociateContext || id == ApiImmAssociateContextEx)
        return ime_binding(id, a);
    ImeState *ic = ime_lookup(a[0]);
    if (!ic || (!ic->slot && !ic->refs && !ic->enumerating) || ime_suspended(ic)) {
        error(InvalidHandle);
        return id == ApiImmGetCompositionStringW || id == ApiImmGetCompositionStringA ? 0xfffffffeu
                                                                                      : 0;
    }
    switch (id) {
    case ApiImmGetCompositionFontA:
    case ApiImmGetCompositionFontW:
    case ApiImmSetCompositionFontA:
    case ApiImmSetCompositionFontW:
        return ime_font(ic, id, a[1]);
    case ApiImmGetCompositionWindow:
    case ApiImmSetCompositionWindow:
    case ApiImmGetCandidateWindow:
    case ApiImmSetCandidateWindow:
        return ime_form(ic, id, a);
    case ApiImmSetOpenStatus:
        return ime_set_open(ic, !!(u32)a[1]);
    case ApiImmGetOpenStatus:
        return ic->open;
    case ApiImmGetConversionStatus:
        if (!a[1] && !a[2])
            return error(87);
        if (a[1])
            save(a[1], 4, ic->mode);
        if (a[2])
            save(a[2], 4, 0); // No sentence prediction or learning.
        return 1;
    case ApiImmSetConversionStatus: {
        unsigned mode = a[1];
        if ((u32)a[2] || (mode && mode != ModeHiragana && mode != ModeKatakana))
            return error(50);
        if (mode == ic->mode)
            return 1;
        if (ic->raw)
            return error(170);
        if (ime_window(ic) && !ime_room(1))
            return 0;
        ic->mode = mode;
        return ime_notice(ic, ChangedMode);
    }
    case ApiImmNotifyIME:
        if ((u32)a[1] == 0x12)
            return (u32)a[2] ? error(87) : ime_select(ic, a[3], 0);
        if ((u32)a[1] == 0x10 || (u32)a[1] == 0x11) {
            int next = (u32)a[1] == 0x10;
            if ((u32)a[2] || !ic->composition.converted || next == ic->visible)
                return error(87);
            if (!ime_room(1))
                return 0;
            ic->visible = next;
            return ime_notice(ic, next ? OpenedChoices : ClosedChoices);
        }
        if ((u32)a[1] != 0x15 || (u32)a[3])
            return error(50);
        switch ((u32)a[2]) {
        case 1:
            return ime_end(ic, 1);
        case 2:
            return ime_keystroke(ic, 32);
        case 3:
            return ime_keystroke(ic, 0x75);
        case 4:
            return ime_end(ic, 0);
        default:
            return error(50);
        }
    case ApiImmSetCompositionStringA:
    case ApiImmSetCompositionStringW:
        return ime_set_string(ic, a, id == ApiImmSetCompositionStringA);
    case ApiImmGetCompositionStringA:
    case ApiImmGetCompositionStringW:
        return ime_data(ic, a, id == ApiImmGetCompositionStringA);
    case ApiImmGetCandidateListW:
    case ApiImmGetCandidateListA:
    case ApiImmGetCandidateListCountW:
    case ApiImmGetCandidateListCountA:
        return ime_list(ic, a, id == ApiImmGetCandidateListA || id == ApiImmGetCandidateListCountA,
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
    ImeState *ic = ime_for_window(w);
    if (!ic || ic->result_window != hwnd)
        return error(87);
    unsigned n = ic->result.to[ic->result.count];
    if (!ime_room(n))
        return 0;
    u16 result[KanaLimit];
    memcpy(result, ic->result.text, 2 * n);
    // A nested callback can start another composition, swap the
    // window procedure, or destroy the original target.
    ic->result_window = 0;
    for (unsigned i = 0; i < n && w->hwnd == hwnd; i++)
        call_target(w, ImeCharacter, result[i], 1);
    return 0;
}
