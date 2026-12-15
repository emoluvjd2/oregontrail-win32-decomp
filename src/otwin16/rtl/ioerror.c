/* DOS to System V error translation used by the Win16 runtime. */
#include <errno.h>

int _doserrno = 0;
char _dosErrorToSV[] = {
    /* DOS 0-9 */
    0, EINVAL, ENOENT, ENOENT, EMFILE, EACCES, EBADF, ENOMEM, ENOMEM, ENOMEM,
    /* 10-19. DOS invalid drive maps to EXDEV on the CD. */
    E2BIG, ENOEXEC, EACCES, EINVAL, EFAULT, EXDEV, EACCES, ENOTSAM, ENOENT, EROFS,
    /* 20-29 */
    ENXIO, EBUSY, EIO, EIO, EIO, EIO, EIO, ENXIO, EBUSY, EIO,
    /* 30-39 */
    EIO, EIO, EACCES, EACCES, ENXIO, ENFILE, ENFILE, EFAULT, EFAULT, EFAULT,
    /* 40-49 */
    EFAULT, EFAULT, EFAULT, EFAULT, EFAULT, EFAULT, EFAULT, EFAULT, EFAULT, EFAULT,
    /* 50-59 */
    ENODEV, EBUSY, EEXIST, ENOENT, EBUSY, ENODEV, EAGAIN, EIO, EIO, EIO,
    /* 60-69 */
    EINVAL, EFBIG, ENOSPC, ENOENT, ENOENT, EACCES, ENODEV, ENOENT, ENFILE, EIO,
    /* 70-79 */
    EAGAIN, EINVAL, EAGAIN, EFAULT, EFAULT, EFAULT, EFAULT, EFAULT, EFAULT, EFAULT,
    /* 80-88 */
    EEXIST, EFAULT, ENOSPC, EIO, ENFILE, EEXIST, EPERM, EINVAL, EIO
};

enum { InvalidParameter = 87, SystemErrorCount = EUCLEAN + 1 };
/* Nonnegative errors are DOS codes. A negative error already encodes errno. */
int near pascal __IOerror(int error)
{
    int code = error;

    if (code >= 0) {
        if (code > (int)sizeof(_dosErrorToSV) - 1) {
invalid:
            code = InvalidParameter;
        }
        _doserrno = code;
        code = _dosErrorToSV[code];
    } else {
        code = -code;
        if (code > SystemErrorCount)
            goto invalid;
        _doserrno = -1;
    }
    errno = code;
    return -1;
}

int near pascal __DOSerror(int error)
{
    __IOerror(error);
    return error;
}
