// USERMSG.CPP. Apply supply losses and report newly deceased travelers.
void CSupplyList::TakeFromWagon()
{
    short i;

    // Trim each loss to the current contents of the wagon.
    // Keep those quantities in the list for the event message.
    if (sl[ox] > Game::usergame->GetOxen()) {
        sl[ox] = Game::usergame->GetOxen();
    }
    if (sl[clothes] > Game::usergame->GetClothing()) {
        sl[clothes] = Game::usergame->GetClothing();
    }
    if (sl[bullet] > Game::usergame->GetBullets()) {
        sl[bullet] = Game::usergame->GetBullets();
    }
    if (sl[wheel] > Game::usergame->GetWheels()) {
        sl[wheel] = Game::usergame->GetWheels();
    }
    if (sl[axle] > Game::usergame->GetAxles()) {
        sl[axle] = Game::usergame->GetAxles();
    }
    if (sl[tongue] > Game::usergame->GetTongues()) {
        sl[tongue] = Game::usergame->GetTongues();
    }
    if (sl[food] > Game::usergame->GetTotalFood()) {
        sl[food] = Game::usergame->GetTotalFood();
    }

    // Apply the losses after the amounts have been checked.
    Game::usergame->SetOxen(Game::usergame->GetOxen() - sl[ox]);
    Game::usergame->SetClothing(Game::usergame->GetClothing() - sl[clothes]);
    Game::usergame->SetBullets(Game::usergame->GetBullets() - sl[bullet]);
    Game::usergame->SetWheels(Game::usergame->GetWheels() - sl[wheel]);
    Game::usergame->SetAxles(Game::usergame->GetAxles() - sl[axle]);
    Game::usergame->SetTongues(Game::usergame->GetTongues() - sl[tongue]);

    // Consume perishable food first. Only the remainder comes from Food.
    if (Game::usergame->GetPerishableFood() < sl[food]) {
        sl[food] -= Game::usergame->GetPerishableFood();
        Game::usergame->SetPerishableFood(0);
        Game::usergame->SetFood(Game::usergame->GetFood() - sl[food]);
    } else {
        Game::usergame->SetPerishableFood(Game::usergame->GetPerishableFood() - sl[food]);
    }
    Game::usergame->SetMoney(Game::usergame->GetMoney() - 100L * sl[dollar]);

    // Clear earlier deaths from the report before recording the new ones.
    // Party slots follow the eight quantities.
    for (i = people; i < people + peoplemax; ++i) {
        if (sl[i] != 0 && Game::usergame->GetHealthCondition(i - people) == dead) {
            sl[i] = 0;
        }
    }
    for (i = people; i < people + peoplemax; ++i) {
        if (sl[i] != 0)
            Game::usergame->SetHealthCondition(i - people, dead);
    }
}
