#ifndef OTWIN_CONSTANT_H
#define OTWIN_CONSTANT_H

// CONSTANT.H and CONSTANTS.H. Both names occur in the Borland records.
// The same 119 definitions appear in 31 modules. Keep the original order
// so the debugger can identify each constant on its recorded line.
//
// Weather, occupations and landmarks are indices into resource tables.
// Temperature and sky conditions are independent. The travel display uses
// the time of day to fade the sky between its daytime and night colors.
//
// The occupation sets the starting cash in cents. A supply list stores
// whole dollars after the seven kinds of goods, then one slot per traveler.
// Health conditions apply to individuals. Group health has a separate scale.

// Temperature bands, from the lowest to the highest.
const int verycold = 0;
const int cold = 1;
const int cool = 2;
const int warm = 3;
const int hot = 4;
const int veryhot = 5;

const int earlyAM = 0;
const int midday = 1;
const int sunset = 2;
const int night = 3;

const int clear = 0;
const int partlycloudy = 1;
const int cloudy = 2;
const int rainy = 3;
const int veryrainy = 4;
const int snowy = 5;
const int verysnowy = 6;
const int thunderstorm = 7;
const int blizzard = 8;
const int hail = 9;
const int duststorm = 10;
const int fog = 11;

const int banker = 0;
const int blacksmith = 1;
const int carpenter = 2;
const int doctor = 3;
const int farmer = 4;
const int merchant = 5;
const int saddlemaker = 6;
const int teacher = 7;

const long bankermoney = 160000L;
const long blacksmithmoney = 80000L;
const long carpentermoney = 80000L;
const long doctormoney = 120000L;
const long farmermoney = 40000L;
const long merchantmoney = 120000L;
const long saddlemakermoney = 80000L;
const long teachermoney = 40000L;

const int steady = 0;
const int strenuous = 1;
const int grueling = 2;

const int filling = 0;
const int meager = 1;
const int barebones = 2;

const int healthy = 0;
const int exhaustion = 1;
const int typhoid = 2;
const int cholera = 3;
const int measles = 4;
const int dysentery = 5;
const int fever = 6;
const int broken_leg = 7;
const int broken_arm = 8;
const int snake_bite = 9;
const int dead = 15;

const int goodhealth = 0;
const int fairhealth = 1;
const int poorhealth = 2;
const int verypoorhealth = 3;

// GetWagonWeightStr advances one label for each threshold exceeded, in pounds.
const int overweight = 3000;
const int heavy = 2000;
const int middling = 1000;

// Add the landmark index to the base resource ID for the desired table.
const int independence = 0;
const int kansas_river = 1;
const int big_blue_river = 2;
const int fort_kearney = 3;
const int chimney_rock = 4;
const int fort_laramie = 5;
const int independence_rock = 6;
const int south_pass = 7;
const int fort_bridger = 8;
const int green_river = 9;
const int soda_springs = 10;
const int fort_hall = 11;
const int snake_river = 12;
const int fort_boise = 13;
const int grande_ronde = 14;
const int fort_walla_walla = 15;
const int dalles = 16;
const int barlow_toll_road = 17;
const int columbia_river = 18;
const int willamette_valley = 19;
// Columns in each landmark's monthly hunting table.
const int buffalo = 0;
const int deer = 1;
const int rabbit = 2;
const int squirrel = 3;
const int elk = 4;
const int bear = 5;
const int pronghorn = 6;
const int goose = 7;
const int chicken = 8;
const int mallard = 9;
const int tumbleweed = 10;
const int no_animal = -1;
const int animal_types = 11;

const int months = 12;
// OnlyIfRain uses the very_common rate once enough rain has accumulated.
const int nonexistent = 0;
const int very_rare = 1;
const int rare = 2;
const int common = 3;
const int very_common = 4;
const int OnlyIfRain = 5;
// Base prices in cents, before the local cost multiplier.
const int oxcost = 2000;
const int clothescost = 1000;
const int bulletcost = 10;
const int wheelcost = 1000;
const int axlecost = 1000;
const int tonguecost = 1000;
const int foodcost = 20;
const int dollarcost = 100;

const int ox = 0;
const int clothes = 1;
const int bullet = 2;
const int wheel = 3;
const int axle = 4;
const int tongue = 5;
const int food = 6;
const int dollar = 7;
const int people = 8;

// The Windows sprite sheets skip the chicken column. The two releases
// use the same order with different integer widths for their local tables.
#define HUNT_ANIMAL_ORDER \
    { rabbit, squirrel, tumbleweed, buffalo, deer, pronghorn, elk, bear, goose, mallard }

#endif
