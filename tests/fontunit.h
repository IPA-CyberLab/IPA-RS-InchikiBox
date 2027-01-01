// Exercise the object pool independently of the screen and any PE.
static void font_objects(void) {
    u8 backup[157];
    memcpy(backup, stack, sizeof backup);
    u32 top = load(STACK + StackSize - 4, 4);
    u64 args[WinArgumentCount] = {0};
    u64 fonts[FontSlots];
    args[0] = (u32)-19;
    args[4] = 700;
    args[6] = 1;
    args[8] = 128;
    args[13] = STACK + StackSize - 4;
    save(args[13], 4, 'x');
    for (unsigned i = 0; i < FontSlots; i++) {
        fonts[i] = graphics_api(ApiCreateFontW, args);
        CHECK(fonts[i] && issued_type(fonts[i]) == ObjFont);
        CHECK(i == 0 || fonts[i] != fonts[i - 1]);
    }
    CHECK(!graphics_api(ApiCreateFontW, args) && last_error == 8);
    u64 f = fonts[0];
    CHECK(select_gdi(from, f) == SystemFont && select_gdi(to, f) == SystemFont);
    CHECK(from->scale.height == 19 && from->scale.width == 19 &&
          from->scale.style == (FontBold | FontUnderline));
    CHECK(!remove_gdi(f));
    CHECK(select_gdi(from, SystemFont) == f && !remove_gdi(f));
    CHECK(select_gdi(to, SystemFont) == f && remove_gdi(f));
    CHECK(!select_gdi(from, f) && !remove_gdi(f));
    CHECK(!custom_scale(from->scale) && !custom_scale(to->scale));
    args[13] = 0;
    u64 replacement = graphics_api(ApiCreateFontA, args);
    CHECK(replacement && replacement != f && remove_gdi(replacement));
    for (unsigned i = 1; i < FontSlots; i++)
        CHECK(remove_gdi(fonts[i]));
    // A soft preference does not require a separate face. Keep the
    // request in the LOGFONT even when the raster mapper is used.
    args[9] = 4;
    u64 preferred = graphics_api(ApiCreateFontA, args);
    CHECK(preferred && font_by_id(preferred)->prefix[24] == 4 && remove_gdi(preferred));
    args[9] = 7;
    CHECK(!graphics_api(ApiCreateFontW, args) && last_error == 50);
    args[9] = 0;
    CHECK(!select_gdi(to, SystemFont + 2) && !select_gdi(from, SystemFont + (1ul << 32)));
    // Error exits leave the font slots and the destination unchanged.
    args[0] = 0x80000000u;
    CHECK(!graphics_api(ApiCreateFontW, args) && last_error == 50);
    args[0] = 18;
    args[13] = STACK;
    memset(stack, 'a', 32);
    CHECK(!graphics_api(ApiCreateFontA, args) && last_error == 87);
    memset(stack, 0, 64);
    save(STACK, 2, 0xd800);
    CHECK(!graphics_api(ApiCreateFontW, args) && last_error == 1113);
    save(STACK, 4, 0xde00d83d);
    f = graphics_api(ApiCreateFontW, args);
    CHECK(f);
    u64 describe[] = {f, 59, STACK + 64};
    memset(stack + 64, 0x47, 93);
    CHECK(!graphics_api(ApiGetObjectA, describe) && stack[64] == 0x47);
    describe[1] = 60;
    CHECK(graphics_api(ApiGetObjectA, describe) == 60 && stack[92] == '?' && !stack[93] &&
          stack[124] == 0x47);
    describe[1] = 92;
    CHECK(graphics_api(ApiGetObjectW, describe) == 92 && load(STACK + 92, 4) == 0xde00d83d &&
          !stack[96] && stack[156] == 0x47);
    CHECK(remove_gdi(f));
    // Queue a copy of a font's settings. Releasing it before the broker
    // reads the list must not lose the selected size or decorations.
    static const u8 sample[8 + FontRecord] = {'I', 'B', 'F', '1', 1, 0, 0, 0,
                                              'A', 0,   0,   0,   8, 0, 3};
    font_data = sample;
    font_length = sizeof sample;
    validate_font();
    init_dc(&view, Width, Height);
    view.screen = 1;
    display_context[0] = &view;
    args[13] = 0;
    args[0] = 32;
    f = graphics_api(ApiCreateFontW, args);
    CHECK(f && select_gdi(&view, f) == SystemFont && !remove_gdi(f));
    save(STACK, 2, 'A');
    u64 text[] = {view.id, 0, 0, STACK, 1};
    CHECK(graphics_api(ApiTextOutW, text) && pending_draw.a == 1);
    CHECK(select_gdi(&view, SystemFont) == f && remove_gdi(f));
    CHECK(draw_cost(&pending_draw) == 1 + ScaledTail + 8);
    Message queued;
    unpack_draw(&queued, pending_draw.data);
    CHECK(queued.op == ScaledText && queued.n == 2 + ScaledTail && queued.data[10] == 32 &&
          queued.data[11] == 32 && queued.data[12] == (FontBold | FontUnderline));
    pending_draw = (Message){0};
    display_context[0] = 0;
    font_data = 0;
    font_length = 0;
    memcpy(stack, backup, sizeof backup);
    save(STACK + StackSize - 4, 4, top);
}
