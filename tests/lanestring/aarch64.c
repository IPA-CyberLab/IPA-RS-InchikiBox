// Independent ARM64 guest implementation of eleven string queries. The
// constants give the logical lengths after normalizing the signed lengths.
typedef unsigned char Byte;
typedef unsigned U;
typedef long long Pair __attribute__((vector_size(16), may_alias));
typedef struct {
  Byte mode, a, b;
} Query;
static const Query queries[] = {{0x00, 0, 0}, {0x46, 0, 0},  {0x39, 0, 0},
                                {0x0c, 0, 0}, {0x71, 0, 0},  {0x10, 3, 12},
                                {0x27, 7, 8}, {0x78, 16, 4}, {0x4f, 3, 8},
                                {0x09, 0, 4}, {0x3c, 16, 16}};
static int symbol(const Byte *src, U index, U mode) {
  if (mode & 1) {
    U bits = src[2 * index] | ((U)src[2 * index + 1] << 8);
    return mode & 2 ? (short)bits : (int)bits;
  }
  return mode & 2 ? (signed char)src[index] : src[index];
}
static void write32(Byte *dst, U x) {
  for (U j = 0; j < 4; j++)
    dst[j] = x >> (8 * j);
}
void transform(const Byte *in, Byte *out) {
  Pair a = *(const Pair *)in, b = *(const Pair *)(in + 16);
  *(Pair *)out = a > b;
  out += 16;
  for (U q = 0; q < sizeof queries / sizeof queries[0]; q++, out += 32) {
    U mode = queries[q].mode, w = 1 + (mode & 1), limit = 16 / w;
    U na = queries[q].a, nb = queries[q].b;
    const Byte *right = in + 16;
    if (q < 5) {
      while (na < limit && symbol(in, na, mode))
        na++;
      while (nb < limit && symbol(right, nb, mode))
        nb++;
    }
    U mask = 0, which = limit;
    for (U j = 0; j < limit; j++) {
      int y = symbol(right, j, mode), hit = 0;
      switch (q) {
      case 0:
      case 4:
      case 5:
        for (U k = 0; k < na && j < nb; k++)
          hit |= symbol(in, k, mode) == y;
        break;
      case 1:
      case 6:
        for (U k = 1; k < na && j < nb; k += 2)
          hit |= symbol(in, k - 1, mode) <= y && y <= symbol(in, k, mode);
        break;
      case 2:
      case 7:
      case 9:
        hit = j >= na ? j >= nb : j < nb && symbol(in, j, mode) == y;
        break;
      default:
        hit = 1;
        for (U k = 0; k < na && j + k < limit; k++)
          if (j + k >= nb ||
              symbol(in, k, mode) != symbol(right, j + k, mode)) {
            hit = 0;
            break;
          }
        break;
      }
      if (q == 5 || ((q == 2 || q == 4 || q == 7 || q == 10) && j < nb))
        hit = !hit;
      if (hit) {
        mask |= 1u << j;
        if (which == limit || (mode & 64))
          which = j;
      }
      for (U k = 0; k < w; k++)
        out[w * j + k] = (mode & 64) && hit ? 255 : 0;
    }
    if (!(mode & 64))
      write32(out, mask);
    U flags =
        !!mask | ((mask & 1) << 11) | ((na < limit) << 7) | ((nb < limit) << 6);
    write32(out + 16, which);
    write32(out + 20, flags);
    write32(out + 24, flags);
    write32(out + 28, mode);
  }
}
