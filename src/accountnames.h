#pragma once
// The built-in directory is virtual, read-only and tied to this volume.
// No domain controller, peer machine or Linux account is consulted.
typedef struct {
    unsigned kind, use;
    const u16 *name, *domain;
} GuestAccount;
static const GuestAccount account_directory[] = {{39, 1, GUEST_LOGIN, 0},
                                                 {1, 5, u"Everyone", u""},
                                                 {11, 5, u"INTERACTIVE", u"NT AUTHORITY"},
                                                 {12, 5, u"SERVICE", u"NT AUTHORITY"},
                                                 {13, 5, u"ANONYMOUS LOGON", u"NT AUTHORITY"},
                                                 {17, 5, u"Authenticated Users", u"NT AUTHORITY"},
                                                 {22, 5, u"SYSTEM", u"NT AUTHORITY"},
                                                 {23, 5, u"LOCAL SERVICE", u"NT AUTHORITY"},
                                                 {24, 5, u"NETWORK SERVICE", u"NT AUTHORITY"},
                                                 {26, 4, u"Administrators", u"BUILTIN"},
                                                 {27, 4, u"Users", u"BUILTIN"},
                                                 {28, 4, u"Guests", u"BUILTIN"},
                                                 {36, 4, u"Remote Desktop Users", u"BUILTIN"}};
enum { FixedAccounts = sizeof account_directory / sizeof *account_directory };
