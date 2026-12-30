// Advances in the default multiline control at 96 DPI. The categories
// come from EM_POSFROMCHAR measurements, not from a system font file.
// Keep the advance of every wide cell, including the missing glyph.
static unsigned edit_pitch(const u8 *g) {
    unsigned cp = little32(g);
    if (cp < 32 || cp >= 127 || little16(g + 4) != 8)
        return little16(g + 4);
    switch (cp) {
    case ' ':
    case '!':
    case '\'':
    case '(':
    case ')':
    case ',':
    case '-':
    case '.':
    case '/':
    case ':':
    case ';':
    case 'I':
    case '[':
    case '\\':
    case ']':
    case 'f':
    case 'i':
    case 'j':
    case 'l':
    case 't':
    case '|':
        return 4;
    case '^':
    case '`':
    case 'r':
    case '{':
    case '}':
    case '~':
        return 5;
    case '"':
    case '*':
        return 6;
    case 'J':
    case 'c':
    case 'k':
        return 7;
    case '&':
    case 'C':
    case 'E':
    case 'K':
    case 'P':
    case 'S':
    case 'X':
    case 'Z':
        return 9;
    case 'B':
    case 'D':
    case 'G':
    case 'H':
    case 'N':
    case 'O':
    case 'Q':
    case 'R':
    case 'U':
    case 'Y':
    case 'w':
        return 10;
    case '%':
        return 11;
    case 'M':
    case 'm':
        return 12;
    case '@':
    case 'W':
        return 14;
    default:
        return 8;
    }
}
// Center the ink of the supplied IBF glyph. If it is wider than the
// destination, merge source columns into the cell so thin marks survive.
typedef struct {
    unsigned left, ink, width;
} EditInk;
static EditInk edit_ink(const u8 *g, unsigned width) {
    unsigned mask = 0;
    for (unsigned row = 0; row < 16; row++)
        mask |= little16(g + 6 + row * 2) & 255;
    if (!mask)
        return (EditInk){0, 0, width};
    unsigned left = __builtin_ctz(mask);
    return (EditInk){left, 32 - __builtin_clz(mask) - left, width};
}
static unsigned edit_bits(EditInk cell, unsigned bits) {
    bits = (bits & 255) >> cell.left;
    if (cell.ink <= cell.width)
        return bits << ((cell.width - cell.ink) / 2);
    unsigned packed = 0;
    for (unsigned i = 0; i < cell.ink; i++)
        if (bits & (1u << i))
            packed |= 1u << (i * cell.width / cell.ink);
    return packed;
}
