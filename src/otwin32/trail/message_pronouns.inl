// USERMSG.CPP, lines 292-322. A party speaks in the plural in the journal.
void CUserMessage::UpdatePronouns(short voice)
{
    short newvoice;

    if (voice < 0)
        return;
    if (voice >= 3)
        return;
    if (CUserGame::usergame->PeopleCount() > 1 && voice == firstperson)
        newvoice = 2;
    else
        newvoice = voice;
    if (currentvoice == newvoice)
        return;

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
    if (CUserGame::usergame->PeopleCount() == 1 && voice == firstperson)
        journalname = pronoun;
    else
        journalname = entity;
}
