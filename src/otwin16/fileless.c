// OREGONSP has no streams. Its only startup entry is a priority-2 near
// routine that immediately returns (original 3:0062 points to 1:0244).
// This routine runs before LibMain without bringing in file services.
void near _setupio(void)
{
}
