void *memset(void *p, int c, u64 n) {
    for (u64 i = 0; i < n; i++)
        ((u8 *)p)[i] = c;
    return p;
}
void *memcpy(void *p, const void *q, u64 n) {
    for (u64 i = 0; i < n; i++)
        ((u8 *)p)[i] = ((const u8 *)q)[i];
    return p;
}
