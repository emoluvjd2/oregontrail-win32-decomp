// User-side DLL shutdown callback invoked by the runtime's exported WEP.
int far pascal __WEP(int status)
{
    (void)status;
    return 1;
}
