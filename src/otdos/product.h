#ifndef PRODUCT_H
#define PRODUCT_H

/* PRODUCT.PF uses the same fields as the later Windows ident_struct.
   The DOS utilities read and write the whole record in one operation. */
struct Product {
    long number;
    int identify, demo, writable;
    int singleUser, available;
    int runsLeft, flags, majorVersion, minorVersion;
    char copyright[41], address1[41], address2[41], phone[41];
    char licensee[41], memberNumber[41], userName[41], name[41];
};

#if defined(CD) || defined(DEMO)
extern struct Product product;
#endif
int CheckProduct(long number, int messages, struct Product *product);
void ReleaseProduct(void);

#endif
