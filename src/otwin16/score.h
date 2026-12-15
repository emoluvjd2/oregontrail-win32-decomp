#ifndef OTWIN16_SCORE_H
#define OTWIN16_SCORE_H

// SCORE.H. InitScoreDlg uses the same weights to total each row and
// print the rate beside it. Every survivor earns the same health score.
// The wagon earns a fixed amount. Oxen, spare parts and clothing earn
// points per item.
//
// For bullets, food and cash the rate is the size of a group worth
// one point. Only complete groups count. The wagon carries money in
// cents, so the score sheet first converts it to whole dollars.

const int good_health_score = 500;
const int fair_health_score = 400;
const int poor_health_score = 300;
const int very_poor_health_score = 200;
const int wagon_score = 50;
const int oxen_score = 4;
const int spare_parts_score = 2;
const int clothing_score = 2;
const int bullet_score = 50;
const int food_score = 25;
const int money_score = 5;

// Occupation multipliers are in tenths. A merchant earns 1.5 times the subtotal.
const int banker_bonus = 10;
const int blacksmith_bonus = 20;
const int carpenter_bonus = 20;
const int doctor_bonus = 10;
const int farmer_bonus = 30;
const int merchant_bonus = 15;
const int saddlemaker_bonus = 25;
const int teacher_bonus = 35;

#endif
