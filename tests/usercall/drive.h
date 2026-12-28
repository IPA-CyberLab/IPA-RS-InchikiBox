static void wait_state(H job, D state) {
    Status st;
    for (D i = 0; i < 300; i++) {
        CHECK(QueryServiceStatus(job, &st), 72);
        if (st.state == state)
            return;
        Sleep(2);
    }
    ExitProcess(73);
}
D start(void) {
    initial();
    H scm = OpenSCManagerW(0, 0, 1);
    CHECK(scm, 74);
    H job = OpenServiceW(scm, NAME, 0xb4);
    CHECK(job && StartServiceW(job, 0, 0), 75);
    wait_state(job, 4);
    Status st;
    for (D i = 0; i < Phases; i++) {
        CHECK(ControlService(job, 4, &st) && st.state == 4, 76);
        verify(i);
    }
    CHECK(ControlService(job, 1, &st) && st.state == 3, 77);
    wait_state(job, 1);
    CHECK(CloseServiceHandle(job) && CloseServiceHandle(scm), 78);
    return 0;
}
