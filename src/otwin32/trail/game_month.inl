// USERGAME.CPP, lines 269-316.
void CUserGame::InitMonth(short m)
{
    short temp;

    SimTime.InitMonth(m);
    LogTime.InitMonth(january);
    Weather = clear;
    Accumsnow = 0;
    switch (m) {
    case march:
        temp = 33;
        Accumrain = 500;
        Accumsnow = random(1200);
        break;
    case april:
        temp = 46;
        Accumrain = 400;
        break;
    case may:
        temp = 55;
        Accumrain = 300;
        break;
    case june:
        temp = 65;
        Accumrain = 200;
        break;
    case july:
        temp = 70;
        Accumrain = 100;
        break;
    case august:
        temp = 68;
        Accumrain = 0;
        break;
    default:
        FatalAppExit(0, OT_TEXT_INVALID_MONTH);
    }
    // Add the random variation to the monthly baseline before converting to a band.
    Temperature = (temp + random(40)) / 20;
    Accumrain += random(100);
}
