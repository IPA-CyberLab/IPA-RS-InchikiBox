static const W address[] = L"\\\\.\\pipe\\Inchiki回覧局";
static void connect_pair(void) {
    H initialized = CreateEventW(0, 1, 0, L"Inchiki回覧局準備");
    inbox.event = CreateEventW(0, 1, 0, 0);
    outbox.event = CreateEventW(0, 1, 0, 0);
    CHECK(initialized && inbox.event && outbox.event, 21);
#ifdef _M_ARM64
    CHECK(!WaitForSingleObject(initialized, 4000), 22);
    channel = CreateFileW(address, 0xc0000000u, 0, 0, 3, 0x40000080u, 0);
    CHECK(channel != BAD, 23);
#else
    channel = CreateNamedPipeW(address, 0x40080003u, 8, 1, 512, 512, 500, 0);
    CHECK(channel != BAD, 24);
    CHECK(!ConnectNamedPipe(channel, &inbox) && GetLastError() == 997, 25);
    CHECK(SetEvent(initialized), 26);
    U n;
    CHECK(!WaitForSingleObject(inbox.event, 4000) && GetOverlappedResult(channel, &inbox, &n, 0) &&
              !n,
          27);
#endif
    close_handle(initialized);
}
static U filled;
static void request_input(void) {
    U n;
    if (!ReadFile(channel, (unsigned char *)&incoming + filled, sizeof incoming - filled, &n,
                  &inbox)) {
        U error = GetLastError();
        if (error == 109 || error == 233)
            offline = 1;
        else
            CHECK(error == 997, 28);
    }
}
static void receive_input(void) {
    U n;
    if (!GetOverlappedResult(channel, &inbox, &n, 0)) {
        U error = GetLastError();
        CHECK(error == 109 || error == 233, 29);
        offline = 1;
        return;
    }
    CHECK(n && n <= sizeof incoming - filled, 30);
    filled += n;
    if (filled == sizeof incoming) {
        CHECK(incoming.signature == Signature && incoming.serial && !incoming.spare &&
                  valid_text(incoming.text),
              31);
        if (incoming.code == Notice) {
            CHECK(incoming.text[0] && incoming.serial > record.received, 32);
            record.received = incoming.serial;
            copy_text(record.item, incoming.text);
            feedback = OTHER L"から届きました";
        } else {
            CHECK(incoming.code == Seen && !incoming.text[0] && incoming.serial <= record.issued,
                  33);
            if (incoming.serial > record.confirmed)
                record.confirmed = incoming.serial;
            feedback = L"確認の返信が届きました";
        }
        if (!write_card())
            feedback = L"保存できませんでした";
        filled = 0;
        redraw();
    }
    request_input();
}
// At most one write outstanding. Its buffer remains unchanged until the
// wait set reports completion. A GUI procedure never blocks on the peer.
static int transmit(U kind, U serial, const W *text) {
    if (writing)
        return 0;
    outgoing.signature = Signature;
    outgoing.code = kind;
    outgoing.serial = serial;
    copy_text(outgoing.text, text);
    U n;
    if (WriteFile(channel, &outgoing, sizeof outgoing, &n, &outbox))
        return n == sizeof outgoing;
    writing = GetLastError() == 997;
    return writing;
}
static void sent_packet(void) {
    U n;
    CHECK(writing && GetOverlappedResult(channel, &outbox, &n, 0) && n == sizeof outgoing, 34);
    writing = 0;
}
static void cancel(Pending *operation) {
    U n;
    if (!CancelIoEx(channel, operation))
        CHECK(GetLastError() == 1168, 35);
    CHECK(!WaitForSingleObject(operation->event, 1500), 36);
    if (!GetOverlappedResult(channel, operation, &n, 0)) {
        U e = GetLastError();
        CHECK(e == 995 || e == 109 || e == 233, 37);
    }
}
static void close_pair(void) {
    if (!offline)
        cancel(&inbox);
    if (writing)
        cancel(&outbox);
    close_handle(channel);
    close_handle(inbox.event);
    close_handle(outbox.event);
}
