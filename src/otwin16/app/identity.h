#ifndef OTWIN16_IDENTITY_H
#define OTWIN16_IDENTITY_H

struct ident_struct {
    long product_number;
    int ident_flag, demo_flag, write_flag;
    int server_flag, server_stat;
    int run_count, misc_flag, major_version, minor_version;
    char copyright[41];
    char mecc_addr1[41], mecc_addr2[41];
    char mecc_phone[41];
    char ident_string[41];
    char member_number[41];
    char user_name[41], product_name[41];
};

typedef char IdentSize[sizeof(ident_struct) == 350 ? 1 : -1];

#endif
