// USERGAME.CPP, lines 437-447.
// Record the stop on arrival, then load the next landmark and its zone's grave.
void CUserGame::UpdateLandmark(short branch)
{
    if (MilesToNext)
        return;

    CurrentTalker = random(TalkersPerLandmark);
    Visited[TotalLandmarks++] = NextLandmark;
    NextLandmark = CLandmark::landmark->GetNextLandmark(branch);
    MilesToNext = CLandmark::landmark->GetDistance(branch);
    CLandmark::landmark->InitData(NextLandmark);
    CGrave::grave->LoadGrave();
}
