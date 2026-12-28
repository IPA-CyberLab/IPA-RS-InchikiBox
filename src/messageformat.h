#include "messagetable.h"
static u32 module_message(u64 base, u32 id, u32 language, MessageText *dest) {
    int index = base ? by_module_address(base, 1) : 0;
    if (index < 0)
        return 6;
    Module *module = module_image(index);
    if (!module->size[2])
        return NoResourceData;
    ResourceKey type = {.number = 11}, name = {.number = 1};
    const u8 *info = resource_info(module, &type, &name, language);
    if (!info)
        return last_error;
    unsigned pos = decode(info, 4), length = decode(info + 4, 4);
    return table_text(image_table(module, pos, length), length, id, dest);
}
// Original Japanese diagnostics, with the same numeric Win32 error IDs.
// No Windows message catalogs or translations are bundled.
static u32 system_message(u32 id, u32 language, MessageText *dest) {
    if (language && language != 0x400 && language != 0x800 && language != 0x11 && language != 0x411)
        return NoResourceLanguage;
    if ((id & 0xffff0000u) == 0x80070000u)
        id &= 0xffff;
    const u16 *value;
    switch (id) {
    case 0:
        value = u"処理が完了しました。";
        break;
    case 2:
        value = u"対象のファイルがありません。";
        break;
    case 3:
        value = u"対象のパスがありません。";
        break;
    case 5:
        value = u"アクセスが許可されていません。";
        break;
    case 6:
        value = u"このハンドルは使用できません。";
        break;
    case 8:
        value = u"利用可能なメモリが不足しています。";
        break;
    case 13:
        value = u"データの形式が正しくありません。";
        break;
    case 18:
        value = u"これ以上ファイルはありません。";
        break;
    case 32:
        value = u"ファイルの共有条件を満たしていません。";
        break;
    case 50:
        value = u"この処理には対応していません。";
        break;
    case 87:
        value = u"引数を確認してください。";
        break;
    case 109:
        value = u"パイプの接続が切れました。";
        break;
    case 122:
        value = u"出力先の容量が不足しています。";
        break;
    case 126:
        value = u"対象のモジュールがありません。";
        break;
    case 127:
        value = u"関数が見つかりません。";
        break;
    case 183:
        value = u"同じ名前の項目があります。";
        break;
    case 234:
        value = u"未取得のデータがあります。";
        break;
    case 259:
        value = u"次の項目はありません。";
        break;
    case 1060:
        value = u"対象のサービスは未登録です。";
        break;
    case 1062:
        value = u"対象のサービスは停止しています。";
        break;
    case 1603:
        value = u"インストール中にエラーが発生しました。";
        break;
    case 1627:
        value = u"インストーラーの処理に失敗しました。";
        break;
    default:
        return MessageMissing;
    }
    dest->used = 0;
    while (*value)
        dest->text[dest->used++] = *value++;
    dest->text[dest->used++] = '\r';
    dest->text[dest->used++] = '\n';
    return 0;
}
static int message_put(MessageText *out, unsigned c) {
    if (out->used == FormatUnits)
        return 0;
    out->text[out->used++] = c;
    return 1;
}
static u32 message_input(u64 source, int wide, MessageText *dst) {
    unsigned bytes;
    if (!guest_text(&source, wide, (u8 *)dst->text, sizeof dst->text, &bytes))
        return last_error == 206 ? 234 : last_error;
    dst->used = bytes / 2;
    return 0;
}
static int format_digit(u16 c) {
    return c >= '0' && c <= '9';
}
static u32 message_insert(MessageText *out, int wide, u64 value, const u16 *fmt, unsigned count,
                          int array) {
    unsigned i = 0, minimum = 0, precision = FormatUnits;
    int left = i < count && fmt[i] == '-';
    if (left)
        i++;
    int zeros = i < count && fmt[i] == '0';
    if (zeros)
        i++;
    while (i < count && format_digit(fmt[i])) {
        minimum = minimum * 10 + fmt[i++] - '0';
        if (minimum > FormatUnits)
            return 234;
    }
    if (i < count && fmt[i] == '.') {
        precision = 0;
        i++;
        while (i < count && format_digit(fmt[i])) {
            precision = precision * 10 + fmt[i++] - '0';
            if (precision > FormatUnits)
                return 234;
        }
    }
    int strwide = wide, large = 0;
    if (i < count && (fmt[i] == 'l' || fmt[i] == 'w' || fmt[i] == 'h')) {
        strwide = fmt[i++] != 'h';
    } else if (count - i >= 3 && fmt[i] == 'I' && fmt[i + 1] == '6' && fmt[i + 2] == '4') {
        if (array)
            return 50;
        i += 3;
        large = 1;
    }
    if (count - i != 1)
        return 50;
    u16 kind = fmt[i];
    MessageText tmp;
    tmp.used = 0;
    int negative = 0;
    if (kind == 's' || kind == 'S') {
        if (large)
            return 50;
        if (!value)
            return 87;
        u32 status = message_input(value, kind == 'S' ? !strwide : strwide, &tmp);
        if (status)
            return status;
        if (tmp.used > precision) {
            tmp.used = precision;
            if (tmp.used && (tmp.text[tmp.used - 1] & 0xfc00) == 0xd800)
                tmp.used--;
        }
        zeros = 0;
    } else if (kind == 'c' && strwide) {
        if (!((u16)value))
            return 87;
        tmp.text[tmp.used++] = value;
    } else {
        if (precision != FormatUnits)
            return 50;
        if (kind != 'u' && kind != 'd' && kind != 'i' && kind != 'x' && kind != 'X')
            return 50;
        unsigned base = kind == 'x' || kind == 'X' ? 16 : 10;
        if (!large)
            value = (u32)value;
        if (kind == 'd' || kind == 'i') {
            if (!large)
                value = (u64)(long)(int)value;
            negative = !!(value >> 63);
            if (negative)
                value = 0 - value;
        }
        u16 digits[20];
        unsigned n = 0;
        do {
            unsigned v = value % base;
            digits[n++] = v < 10 ? '0' + v : (kind == 'X' ? 'A' : 'a') + v - 10;
            value /= base;
        } while (value);
        while (n)
            tmp.text[tmp.used++] = digits[--n];
    }
    unsigned words = tmp.used + negative;
    unsigned pad = minimum > words ? minimum - words : 0;
    if (words + pad > FormatUnits - out->used)
        return 234;
    if (negative && !left && zeros)
        out->text[out->used++] = '-';
    if (!left)
        for (unsigned j = 0; j < pad; j++)
            out->text[out->used++] = zeros ? '0' : ' ';
    if (negative && (left || !zeros))
        out->text[out->used++] = '-';
    memcpy(out->text + out->used, tmp.text, 2 * tmp.used);
    out->used += tmp.used;
    if (left)
        for (unsigned j = 0; j < pad; j++)
            out->text[out->used++] = ' ';
    return 0;
}
static u32 expand_message(MessageText *out, const MessageText *input, int wide, u32 flags,
                          u64 args) {
    int ignore = !!(flags & 0x200), array = !!(flags & 0x2000);
    const u16 *s = input->text;
    unsigned n = input->used;
    out->used = 0;
    for (unsigned i = 0; i < n;) {
        unsigned c = s[i++];
        if (c == '%' && i < n) {
            c = s[i++];
            if (c == '0')
                break;
            if (format_digit(c)) {
                unsigned number = c - '0';
                if (i < n && format_digit(s[i]))
                    number = 10 * number + s[i++] - '0';
                if (ignore) {
                    i -= number > 9 ? 2 : 1;
                    c = '%';
                } else {
                    const u16 *fmt = u"s";
                    unsigned count = 1;
                    if (i < n && s[i] == '!') {
                        unsigned start = ++i;
                        while (i < n && s[i] != '!')
                            i++;
                        if (i == n || i == start)
                            return 87;
                        fmt = s + start;
                        count = i++ - start;
                    }
                    if (!args)
                        return 87;
                    // Both Windows x64 and Windows ARM64 use eight-byte
                    // variadic slots. Arguments is a pointer to the va_list.
                    u64 base = array ? args : load(args, 8);
                    if (!base || base > ~0ul - 8 * number)
                        return 87;
                    u32 status = message_insert(out, wide, load(base + 8 * (number - 1), 8), fmt,
                                                count, array);
                    if (status)
                        return status;
                    continue;
                }
            } else if (c == 'n') {
                if (!message_put(out, '\r'))
                    return 234;
                c = '\n';
            } else if (c == 'r')
                c = '\r';
            else if (c == 't')
                c = '\t';
            else if (c != '%' && c != ' ' && c != '.' && c != '!')
                return 50;
        } else if ((flags & 255) == 255 && (c == '\r' || c == '\n')) {
            if (c == '\r' && i < n && s[i] == '\n')
                i++;
            c = ' ';
        }
        if (!message_put(out, c))
            return 234;
    }
    return 0;
}
static u64 format_message_api(int wide, const u64 *a) {
    u32 flags = a[0], lang = a[3], size = a[5], origin = flags & 0x1c00;
    if (!a[4] || !origin || ((origin & 0x400) && origin != 0x400) || flags & ~0x3fffu)
        return error(87);
    if (((flags & 255) && (flags & 255) != 255) || (origin != 0x400 && lang > 0xffff))
        return error(50);
    MessageText input, out;
    u32 status = 0, prior = last_error;
    if (origin == 0x400)
        status = message_input(a[1], wide, &input);
    else {
        status = MessageMissing;
        if (origin & 0x800)
            status = module_message(a[1], a[2], lang, &input);
        if ((origin & 0x1000) && (status == MessageMissing ||
                                  (status >= NoResourceData && status <= NoResourceLanguage)))
            status = system_message(a[2], lang, &input);
    }
    if (!status)
        status = expand_message(&out, &input, wide, flags, a[6]);
    if (status)
        return error(status);
    unsigned length = wide ? out.used : ansi_bytes((const u8 *)out.text, 2 * out.used, 0);
    u64 ptr = a[4];
    unsigned width = wide ? 2 : 1;
    if (flags & 0x100) {
        access_at(ptr, 8, W);
        if (size > HeapBytes / width)
            return error(8);
        if (size <= length)
            size = length + 1;
        Block *block = allocate(size * width, LocalFixed);
        if (!block)
            return error(8);
        ptr = block->handle;
    } else if (size <= length)
        return error(122);
    u8 *buf = access_at(ptr, width * (length + 1), W);
    if (wide)
        memcpy(buf, out.text, 2 * length);
    else
        ansi_bytes((const u8 *)out.text, 2 * out.used, buf);
    encode(buf + length * width, width, 0);
    if (flags & 0x100)
        save(a[4], 8, ptr);
    last_error = prior;
    return length;
}
