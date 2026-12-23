/* MECC product registration and single-user checking. */

#include <conio.h>
#include <dos.h>
#include <fcntl.h>
#include <io.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <ottext.h>
#include "product.h"

static char productFile[] = "product.pf";

static struct ftime lastUse;

int NetworkDrive(void);
int ProductIdle(void);
void MarkProductInUse(void);
int ReadProduct(struct Product *product);
int WriteProduct(struct Product *product);
void MissingProduct(void);
void UnregisteredProduct(void);
void DemoExpired(void);
void ProductInUse(struct Product *product);
void EndNotice(void);

/* A zero product number lets the caller accept any edition. Silent checks
   make the same decisions without clearing the screen for a notice. */
int CheckProduct(long number, int messages, struct Product *product)
{
    if (access(productFile, 0) || !ReadProduct(product)) {
        if (messages) {
            MissingProduct();
            return 0;
        }
        return 0;
    }

    if (product->identify && !strlen(product->licensee)) {
        if (messages) {
            UnregisteredProduct();
            return 0;
        }
        return 0;
    }

    if (number && product->number != number) {
        if (messages) {
            UnregisteredProduct();
            return 0;
        }
        return 0;
    }

    if (product->demo) {
        if (product->runsLeft) {
            product->runsLeft--;
            WriteProduct(product);
        } else {
            if (messages) {
                DemoExpired();
                return 0;
            }
            return 0;
        }
    }

    if (product->singleUser && !product->available) {
        if (messages) {
            ProductInUse(product);
            return 0;
        }
        return 0;
    }
    return 1;
}

/* Only a network drive needs a reservation visible to other users. */
static int ClaimProduct(void)
{
    int idle;

    if (NetworkDrive()) {
        idle = ProductIdle();
        if (idle)
            MarkProductInUse();
        return idle;
    }
    return 1;
}

/* The original timestamp was saved before marking the file in use. */
void ReleaseProduct(void)
{
    int handle;

    if (NetworkDrive() && !access(productFile, 6) &&
        (handle = open(productFile, O_WRONLY)) >= 0) {
        setftime(handle, &lastUse);
        close(handle);
    }
}

/* DOS file dates count years from 1980. Leave the two-second field
   alone since the reservation is checked to the nearest minute. */
void MarkProductInUse(void)
{
    struct date today;
    struct time now;
    struct ftime stamp;
    int handle;

    getdate(&today);
    gettime(&now);
    if (!access(productFile, 6) && (handle = open(productFile, O_RDWR)) >= 0) {
        getftime(handle, &stamp);
        stamp.ft_day = today.da_day;
        stamp.ft_month = today.da_mon;
        stamp.ft_year = today.da_year - 1980U;
        stamp.ft_min = now.ti_min;
        stamp.ft_hour = now.ti_hour;
        setftime(handle, &stamp);
        close(handle);
    }
}

/* DOS 3.1 added the IOCTL request for remote drives. Drive zero selects
   the current drive. DOS returns the remote flag in bit 12 of DX. */
int NetworkDrive(void)
{
    union REGS regs;

    if ((_osmajor == 3 && _osminor == 0) || _osmajor < 3)
        return 0;
    regs.h.ah = 0x44;
    regs.h.al = 9;
    regs.h.bl = 0;
    intdos(&regs, &regs);
    return (regs.x.dx & 0x1000) > 0;
}

/* A timestamp from another day no longer reserves the program. On the
   same day, compare elapsed minutes against the half-hour interval. */
int ProductIdle(void)
{
    unsigned last, current;
    struct date today;
    struct time now;
    int year;

    getdate(&today);
    gettime(&now);
    if (!(year = lastUse.ft_year))
        return 1;
    if (year + 1980 != today.da_year || today.da_mon != lastUse.ft_month ||
        today.da_day != lastUse.ft_day)
        return 1;
    last = lastUse.ft_min + lastUse.ft_hour * 60;
    current = now.ti_min + now.ti_hour * 60;
    if (current - last >= 30)
        return 1;
    return 0;
}

/* Keep the previous timestamp for ReleaseProduct. The availability
   flag is recalculated each time the file is read. */
int ReadProduct(struct Product *product)
{
    int handle;

    if ((handle = open(productFile, O_RDONLY | O_BINARY, 0)) == -1)
        return 0;
    getftime(handle, &lastUse);
    if (read(handle, product, sizeof *product) != sizeof *product) {
        close(handle);
        return 0;
    }
    close(handle);
    if (product->singleUser)
        product->available = ClaimProduct();
    else
        product->available = 1;
    return 1;
}

/* The demo updates its remaining run count only on writable copies. */
int WriteProduct(struct Product *product)
{
    int handle;

    if (!product->writable)
        return 0;
    if ((handle = open(productFile, O_RDWR | O_BINARY)) == -1)
        return 0;
    if (write(handle, product, sizeof *product) != sizeof *product) {
        close(handle);
        return 0;
    }
    close(handle);
    return 1;
}

void MissingProduct(void)
{
    clrscr();
    printf("\n\n\n%s", OT_DISK_ERROR);
    printf("\n%s", OT_FILES_MISSING);
    EndNotice();
}

void UnregisteredProduct(void)
{
    clrscr();
    printf(OT_MEMBERSHIP);
    printf(OT_NOT_REGISTERED);
    printf(OT_DUPLICATE);
    printf(OT_WORKING_COPIES);
    EndNotice();
}

void DemoExpired(void)
{
    clrscr();
    printf(OT_DEMO_COPY);
    printf(OT_TIME_UP);
    printf(OT_CALL_MECC);
    printf(OT_LEGAL_COPY);
    EndNotice();
}

/* The contact number is supplied by the product record. */
void ProductInUse(struct Product *product)
{
    clrscr();
    printf(OT_UNAVAILABLE);
    printf(OT_SINGLE_USER);
    printf(OT_OTHER_USER);
    printf(OT_NETWORK);
    printf(OT_TRY_LATER);
    printf(OT_NETWORK_LICENSE);
    printf(OT_PHONE, product->phone);
    printf(OT_DETAILS);
    EndNotice();
}

/* All four notices call this hook. None of the editions waits for a key. */
void EndNotice(void)
{
}

/* The original closes the handle even when open reports an error. */
int CreateProductFile(void)
{
    int handle;

    if ((handle = open(productFile, O_CREAT | O_RDWR | O_BINARY,
                       S_IREAD | S_IWRITE)) < 0) {
        close(handle);
        return 0;
    }
    close(handle);
    return 1;
}
