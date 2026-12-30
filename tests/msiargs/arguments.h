// Work only with our approved job.exe. On the first launch this service
// expects three ordered arguments. On a later boot it gets just its name.
static void control_arguments(D argc, W **argv) {
    static const W *const wanted[] = {L"日本 Offline", L"two words", L"v1.2.3"};
    CHECK(argc == 1 || argc == 4, 35);
    if (argc == 1) {
        mark('B');
        return;
    }
    for (D i = 1; i < argc; i++) {
        CHECK(argv[i], 36);
        for (D j = 0;; j++) {
            CHECK(argv[i][j] == wanted[i - 1][j], 37);
            if (!argv[i][j])
                break;
        }
    }
    mark('A');
}
