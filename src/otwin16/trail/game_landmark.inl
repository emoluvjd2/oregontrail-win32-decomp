void CUserGame::UpdateLandmark(short branch)
{
    if (!MilesToNext) {
        CurrentTalker = random(TalkersPerLandmark);
        Visited[TotalLandmarks++] = NextLandmark;  // Save the stop before moving on.
        NextLandmark = Route::landmark->GetNextLandmark(branch);
        MilesToNext = Route::landmark->GetDistance(branch);
        Route::landmark->InitData(NextLandmark);
        Graveyard::grave->LoadGrave();
    }
}
