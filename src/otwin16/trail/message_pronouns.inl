// Choose the pronouns and matching verb forms for the next pass.
//
// The dialog speaks to the player in the second person. The journal
// uses the first person. Its wording changes when the number of
// survivors falls to one.
//
// Reuse the string resources while the effective voice is unchanged.
// Each group starts with the dialog form, then the singular and plural
// journal forms. The capitalized strings have their own buffers so a
// mid-sentence substitution still uses the original spelling.
void CUserMessage::UpdatePronouns(short voice)
{
    short newvoice;

#if __BORLANDC__ == 0x410
    if (voice >= 0 && voice < numvoices) {
#else
    // BC5 needs separate exits here and below to keep the original
    // short tests followed by near jumps.
    if (voice < 0) return;
    if (voice >= numvoices) return;
    {
#endif
        if (Game::usergame->PeopleCount() > 1 && voice == firstperson)
            newvoice = firstpersonplural;
        else
            newvoice = voice;

#if __BORLANDC__ == 0x410
        if (currentvoice != newvoice) {
#else
        if (currentvoice == newvoice) return;
        {
#endif
            LoadString(Main::hInstance, (UINT)(550 + newvoice), pronoun, pronounsize);
            LoadString(Main::hInstance, (UINT)(550 + newvoice), capitalpronoun, pronounsize);
            AnsiUpperBuff(capitalpronoun, 1);
            LoadString(Main::hInstance, (UINT)(553 + newvoice), possessive, pronounsize);
            LoadString(Main::hInstance, (UINT)(556 + newvoice), passive, pronounsize);
            LoadString(Main::hInstance, (UINT)(561 + newvoice), lostword, pronounsize);
            LoadString(Main::hInstance, (UINT)(561 + newvoice), capitallost, pronounsize);
            LoadString(Main::hInstance, (UINT)(567 + newvoice), hasword, pronounsize);
            LoadString(Main::hInstance, (UINT)(564 + newvoice), isword, pronounsize);
            AnsiUpperBuff(capitallost, 1);
            currentvoice = newvoice;

            // A lone writer can refer to the named person as I.
            if (Game::usergame->PeopleCount() == 1 && voice == firstpersonsingular)
                journalname = pronoun;
            else
                journalname = entity;
        }
    }
}
