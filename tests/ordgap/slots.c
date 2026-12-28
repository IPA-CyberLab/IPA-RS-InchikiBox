static volatile unsigned bias = 37;
static volatile unsigned *volatile offset = &bias;
unsigned First(unsigned input) {
    return *offset + input;
}
unsigned Last(unsigned input) {
    return *offset - input;
}
