/* Route runtime diagnostics through the application's error dialog. */
void _errorBox(const char *message);

void __ErrorMessage(const char *message)
{
    _errorBox(message);
}
