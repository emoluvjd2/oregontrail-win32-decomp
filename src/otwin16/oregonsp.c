// This resource DLL needs no additional application initialization.
int far pascal LibMain(unsigned int instance, unsigned int dataSegment,
                       unsigned int heapSize, char far *commandLine)
{
    (void)instance;
    (void)dataSegment;
    (void)heapSize;
    (void)commandLine;
    return 1;
}
