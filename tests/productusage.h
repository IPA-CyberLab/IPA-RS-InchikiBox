// Internal volume format and date boundaries. The guest never selects a day.
static void check_product_usage(void) {
    ProductRecord *r = &saved_product;
    CHECK(!r->links.n && !product_has_usage(r) && !state_dirty);
    Name key = {u"{B14D613C-6988-47D0-A049-5032302966CF}"};
    r->fields[ProductId] = r->fields[ProductUpgrade] = key;
    Message m = {.op = ProductFeatureUse, .n = 39};
    for (unsigned i = 0; i < 38; i++)
        m.data[i] = key.ch[i];
    for (unsigned i = 0; i < LinkFeatures; i++) {
        ProductLink x = {.kind = i == 14 ? LinkAbsent : LinkLocal};
        x.name.ch[0] = 'A' + i;
        CHECK(product_link_add(&r->links, &x));
    }
    u64 day = file_ticks((Civil){.year = 2028, .month = 2, .day = 28, .hour = 15});
    m.data[38] = 'A';
    CHECK(inspect_allowed(&m) && product_usage_request(&m, day) == 1603);
    m.a = 1;
    CHECK(!inspect_allowed(&m));
    m.data[38] = 'O';
    CHECK(product_usage_request(&m, day) == 1603);
    m.data[38] = 'a';
    CHECK(product_usage_request(&m, day) == 1606);
    m.data[38] = 'A';
    m.data[2] = '0';
    CHECK(product_usage_request(&m, day) == 1605);
    m.data[2] = key.ch[2];
    CHECK(product_usage_request(&m, 0) == 1610 && product_usage_request(&m, ~0ul) == 1610);
    m.a = 2;
    CHECK(product_usage_request(&m, day) == 87);
    m.a = 1;
    m.n = 38;
    CHECK(product_usage_request(&m, day) == 87);
    m.n = 40;
    CHECK(product_usage_request(&m, day) == 87);
    m.n = 39;
    CHECK(!state_dirty && !product_has_usage(r));
    CHECK(!product_usage_request(&m, day - 1) && state_dirty && m.b == 1 &&
          m.c == ((48 << 9) | (2 << 5) | 28));
    state_dirty = 0;
    m.a = 0;
    CHECK(!product_usage_request(&m, day) && m.b == 1 && !state_dirty);
    m.a = 1;
    CHECK(!product_usage_request(&m, day) && m.b == 2 && m.c == ((48 << 9) | (2 << 5) | 29));
    m.data[38] = 'P';
    u64 end = file_ticks((Civil){.year = 2108, .month = 1, .day = 1}) - JST_OFFSET;
    CHECK(!product_usage_request(&m, end - 1) && m.b == 1 && m.c == ((127 << 9) | (12 << 5) | 31));
    CHECK(product_usage_request(&m, end) == 1610 && r->uses[15] == 1);
    r->uses[15] = ~0u;
    CHECK(product_usage_request(&m, day) == 1610 && r->uses[15] == ~0u);
    u8 fields[ProductBytes], history[ProductUsageBytes];
    product_encode(fields, r);
    save_product_usage(fields, r);
    for (unsigned part = 0; part < 2; part++) {
        unsigned at = usage_offset(part);
        CHECK(!decode(fields + at - 2, 2));
        memcpy(history + part * UsagePart, fields + at, UsagePart);
    }
    ProductRecord recovered = {.links = r->links};
    CHECK(load_product_usage(&recovered, history, sizeof history));
    CHECK(recovered.uses[0] == 2 && recovered.uses[15] == ~0u &&
          recovered.used_on[0] == r->used_on[0]);
    CHECK(!load_product_usage(&recovered, history, sizeof history - 1));
    encode(history, 4, 16);
    encode(history + 4, 2, (120 << 9) | (2 << 5) | 29);
    CHECK(!load_product_usage(&recovered, history, sizeof history) && recovered.uses[0] == 2);
    encode(history + 4, 2, r->used_on[0]);
    encode(history + 6 * 14, 4, 1);
    encode(history + 6 * 14 + 4, 2, r->used_on[0]);
    CHECK(!load_product_usage(&recovered, history, sizeof history) && recovered.uses[0] == 2);
    memset(history, 0, sizeof history);
    CHECK(!load_product_usage(&recovered, history, sizeof history));
    encode(history + 4, 2, r->used_on[0]);
    CHECK(!load_product_usage(&recovered, history, sizeof history));
    *r = (ProductRecord){0};
    state_dirty = 0;
}
