"""Compare Borland Win16 C++ object functions with complete NE code ranges.

Direct comparisons use relocation-free OMF code and exact decorated names
in the original debug scopes. Functions requiring symbol or segment fixups
are reported separately.
"""

import argparse
from copy import copy
from functools import lru_cache
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import tempfile

from dump_otwin16_debug import BorlandDebug
from win16_sources import SUBDIR_INCLUDES, historical_sources, include_option, stage_bc5, unit_source


ROOT = Path(__file__).resolve().parents[3]
EXE_UNITS = {
    'animate': 1, 'aboutani': 6, 'landmark': 3, 'usermsg': 1,
    'boxstate': 4, 'riverframes': 6, 'travelstate': 8,
}


# The CD uses a 63-character decorated name. BC5 spells out all six
# trailing integer parameters of RIVER.CPP's setup routine.
RIVER_SETUP = '@RiverCrossClass@SetupAniObject$quiuin15AnimationObjectnuiupzoA'
RIVER_SETUP_OMF = '@RiverCrossClass@SetupAniObject$quiuin15AnimationObjectnuiupzciiiiii'


CLEAR_OFFSCREEN = '@AnimationObject@ClearOffscreen$qm5Imageupzc'
COPY_OBJECT = '@AnimationObject@CopyObject$qm15AnimationObjectupzcm5Image'


# One representative object per group of original module constants.
# The expected types and values come from the EXE, including the high word
# of 32-bit color values. These names are independent of DGROUP storage.
MODULE_CONSTANTS = {
    'huntgame': ('HUNTING', (
        'back_width', 'back_height', 'back_x', 'back_y', 'max_animals', 'max_objects',
        'max_frame_size', 'hunt_trans_color', 'num_animals',
        'buffalo', 'deer', 'rabbit', 'squirrel', 'elk', 'bear', 'pronghorn', 'goose',
        'chicken', 'mallard', 'tumbleweed', 'no_animal', 'nonexistent', 'very_rare',
        'rare', 'common', 'very_common', 'OnlyIfRain',
    )),
    'riverobj': ('RIVER', (
        'max_buffer_size', 'river_trans_color', 'river_back_width', 'river_back_height',
        'bank_width', 'bank_height', 'wagon_width', 'wagon_height', 'ox_width', 'ox_height',
        'corner_width', 'corner_height', 'barrel_width', 'barrel_height', 'hat_width',
        'hat_height', 'right_bank_id', 'left_bank_id', 'float_phases', 'ferry_phases',
        'float_sink_phases', 'ferry_sink_phases',
    )),
    'trdmodel': ('TRDMODEL', (
        'traderjim', 'miles', 'biglouie', 'rebecca', 'marnie', 'celinda',
        'sioux', 'jacob', 'alonzo',
    )),
    'mainwin': ('OREGON', ('clr_water_cycle', 'clr_fire_cycle')),
    'usergame': ('USERGAME', (
        'peoplemax', 'namelength', 'oxenmax', 'clothesmax', 'bulletsmax', 'foodmax', 'wheelmax',
        'axlemax', 'tonguemax', 'needox', 'needwheel', 'needaxle', 'needtongue',
        'resting', 'delayed', 'waiting',
        'broken_leg', 'broken_arm', 'snake_bite', 'dead', 'blacksmith', 'carpenter', 'farmer',
        'thunderstorm', 'blizzard', 'hail', 'duststorm', 'fog',
        'emptywagonweight', 'clothesweight', 'boxbulletsweight', 'wheelweight', 'axleweight',
        'tongueweight', 'middling', 'heavy', 'overweight',
        'january', 'march', 'april', 'may', 'june', 'july', 'august', 'clear',
        'banker', 'doctor', 'merchant', 'saddlemaker', 'teacher',
        'yokedoxenmax', 'healthy', 'rainy', 'veryrainy', 'snowy', 'verysnowy',
        'oxcost', 'clothescost', 'bulletcost', 'wheelcost', 'axlecost', 'tonguecost',
        'foodcost', 'dollarcost',
    )),
    'usermsg': ('USERMSG', (
        'secondperson', 'firstperson', 'pronounsize', 'maxmessagesize',
    )),
    'supply': ('USERMSG', (
        'ox', 'clothes', 'bullet', 'wheel', 'axle', 'tongue', 'food', 'dollar', 'numsupplies',
    )),
    'rndevent': ('RNDEVENT', (
        'eventtypes', 'scenesperevent', 'summerscene', 'winterscene', 'clouds',
    )),
    'landdata': ('LANDMARK', (
        'september', 'november', 'lmoffset', 'spkr1name', 'spkr1text', 'spkr1wavefile',
    )),
    'landmark': ('LANDMARK', (
        'independence', 'kansas_river', 'big_blue_river', 'fort_kearney', 'chimney_rock',
        'fort_laramie', 'independence_rock', 'south_pass', 'fort_bridger', 'green_river',
        'soda_springs', 'fort_hall', 'snake_river', 'fort_boise', 'grande_ronde',
        'fort_walla_walla', 'dalles', 'barlow_toll_road', 'columbia_river', 'willamette_valley',
        'scenic', 'river', 'fort', 'months', 'animal_types', 'cStringsPerGroup',
        'TalkersPerLandmark', 'landmarkname', 'wavefilename', 'shortname',
    )),
    'legends': ('LEGENDS', (
        'LEGEND_MAX', 'LEGEND_NAME_LEN', 'LEGEND_SCORE_LEN',
    )),
    'travel': ('TRAVEL', (
        'clr_background', 'clr_shadow', 'clr_lighted', 'clr_sky', 'clr_ground', 'clr_redline',
        'num_water_colors', 'num_fire_colors', 'cr_green_grass', 'cr_brown_grass',
        'cr_blue_sky', 'cr_snow', 'verycold', 'cold', 'cool', 'warm', 'hot', 'veryhot',
        'steady', 'strenuous', 'grueling', 'filling', 'meager', 'barebones',
    )),
    'trvbox': ('TRVBOX', (
        'ox_wagon_delay', 'ox_grass_delay', 'ox_mountain_delay', 'ox_wagon_space', 'visible_range',
        'cr_gray_sky', 'sunset', 'night', 'partlycloudy',
    )),
    'rivmodel': ('RIVMODEL', (
        'people', 'fordOK', 'fordStuck', 'fordSink', 'fordTip', 'floatOK', 'floatTip',
        'ferryOK', 'ferryBreak', 'ford', 'caulk', 'ferry', 'guide', 'waitandsee',
        'stuck', 'notstuck', 'roughcrossing', 'tipped', 'tippedwithlosses', 'gotwet', 'sunk',
    )),
    'river': ('RIVER', (
        'num_river_objects', 'left_bank_obj', 'right_bank_obj', 'crossing_obj', 'sinking_obj',
        'ox_obj', 'corner_obj', 'barrel_obj', 'hat_obj', 'ford_phases', 'ford_sink_phases',
        'river_back_x', 'river_back_y',
    )),
    'rafting': ('RAFTING', (
        'raft_back_width', 'raft_back_height', 'raft_back_x', 'raft_back_y',
        'raft_trans_color', 'raft_num_objects', 'raft_max_frame_size', 'raft', 'rock1', 'rock2', 'rock3',
    )),
}


# The compiler gives the USERMSG startup routine a local name in the
# object file. Its original debug scope has neither a public nor lines.
MESSAGE_CTOR = '@CUserMessage@$bctr$qv'
MESSAGE_INIT = '@_STCON0_$qv'
FILL_MESSAGE = '@CUserMessage@FillInMessage$qui'
MESSAGE_TOKENS = '2ADHILMNOSUWn'


EVENT_CLASSES = (
    'CDeath', 'CDeadOx', 'CWellAgain', 'CEatAnOx', 'CBlizzard', 'CDustStorm',
    'CFog', 'CFoundFruit', 'CNoWater', 'CSickOx', 'CGraveSite', 'CThunderstorm',
    'CAbandonedWagon', 'CBadWater', 'CBrokenArm', 'CBrokenLeg', 'CBrokenAxle',
    'CBrokenTongue', 'CBrokenWheel', 'CHail', 'CImpassableTrail', 'CIndianHelp',
    'CLostOx', 'CLostPerson', 'CLostTrail', 'CNoGrass', 'CRoughTrail',
    'CSnakeBite', 'CSnowBound', 'CSpoiledMeat', 'CWrongTrail', 'CSickPerson',
    'CThief', 'CWagonFire',
)


# These DoEvent methods each call CopyDefaults once and some also call
# DoDelay. Both are earlier definitions in the same object. The last
# column specifies that optional second direct call.
EVENT_HANDLERS = [
    ('CBlizzard', 12, True),
    ('CDeadOx', 18, False),
    ('CWellAgain', 8, False),
    ('CEatAnOx', 48, True),
    ('CDeath', 29, True),
    ('CDustStorm', 6, True),
    ('CFog', 6, True),
    ('CFoundFruit', 15, False),
    ('CNoWater', 6, False),
    ('CSickOx', 25, False),
    ('CThunderstorm', 12, True),
    ('CGraveSite', 4, False),
    ('CAbandonedWagon', 20, False),
    ('CBadWater', 6, False),
    ('CBrokenArm', 21, False),
    ('CBrokenLeg', 21, False),
    ('CHail', 12, True),
    ('CImpassableTrail', 4, True),
    ('CIndianHelp', 34, False),
    ('CLostOx', 4, True),
    ('CLostPerson', 13, True),
    ('CLostTrail', 4, True),
    ('CNoGrass', 13, False),
    ('CRoughTrail', 6, False),
    ('CSnakeBite', 21, False),
    ('CSnowBound', 4, True),
    ('CSpoiledMeat', 18, False),
    ('CWrongTrail', 4, True),
    ('CSickPerson', 63, False),
    ('CThief', 53, False),
    ('CWagonFire', 40, False),
]

TRAVEL_CROSSING = '@TravelClass@InitRiverCrossing$qui'
TRAVEL_DLG = '@TRAVELDLGPROC$QUIUSUSL'
TRAVEL_COMMAND = '@ProcessTrvCommand$quiuil'
TRAVEL_TABLE_BYTES = {TRAVEL_DLG: 114, TRAVEL_COMMAND: 84}
TRAVEL_HANDLERS = (TRAVEL_CROSSING, TRAVEL_DLG, TRAVEL_COMMAND)
TRAVEL_INIT = '@TravelClass@Init$quiui'

# Unit, exact Borland public, number of required OMF fixups for that function.
TALK_PROC = '@TALKDLGPROC$QUIUSUSL'
METHOD_PROC = '@RIVERMETHODDLGPROC$QUIUSUSL'
METHOD_HELP = '@RIVERMETHODEXPDLGPROC$QUIUSUSL'
# TRVDLG.CPP's Drop strings follow Choose Route, Party Status and Rest.
DROP_STRING_OFFSET = 474
ROUTE_PROC = '@CHOOSEROUTEDLGPROC$QUIUSUSL'
STATUS_PROC = '@PARTYSTATUSDLGPROC$QUIUSUSL'
REST_PROC = '@RESTDLGPROC$QUIUSUSL'
RATIONS_PROC = '@CHANGERATIONSDLGPROC$QUIUSUSL'
PACE_PROC = '@CHANGEPACEDLGPROC$QUIUSUSL'
EVENT_PROC = '@EVENTDLGPROC$QUIUSUSL'
INIT_EVENT = '@InitEventDlg$qui'
PAINT_EVENT = '@PaintEventDlg$qui'
WELCOME_PROC = '@WELCOMEDLGPROC$QUIUSUSL'
START_DATE_PROC = '@STARTDATEDLGPROC$QUIUSUSL'
INTRO_PROC = '@INTRODLGPROC$QUIUSUSL'
STORE_PROC = '@STOREDLGPROC$QUIUSUSL'
STORE_INFO = '@GetStoreInfo$quii'
STORE_EXPLAIN = '@STOREEXPLAINDLGPROC$QUIUSUSL'
STORE_TABLE_BYTES = {STORE_PROC: 84, STORE_EXPLAIN: 40}
WHO_AM_I = '@WHOAMIDLGPROC$QUIUSUSL'
WHO_AM_I_EXPLAIN = '@WHOAMIEXPLAINDLGPROC$QUIUSUSL'
SCORE_PROC = '@SCOREDLGPROC$QUIUSUSL'
SCORE_INIT = '@InitScoreDlg$qui'


SIM_SPEED_PROC = '@SIMSPEEDDLGPROC$QUIUSUSL'
HUNT_TIME_PROC = '@HUNTTIMEDLGPROC$QUIUSUSL'
HUNT_RESULTS_PROC = '@HUNTRESULTSDLGPROC$QUIUSUSL'
TITLE_PROC = '@TITLEDLGPROC$QUIUSUSL'
TITLE_LEGENDS = '@BuildListOfLegends$quin12TitleDlgInfo'
TITLE_INIT = '@InitTitleDlg$quin12TitleDlgInfo'
TITLE_PAINT = '@PaintTitleDlg$quin12TitleDlgInfo'
TITLE_HANDLERS = (TITLE_PROC, TITLE_LEGENDS, TITLE_INIT, TITLE_PAINT)
TITLE_TABLE_BYTES = 60

TRADE_DUDE = '@TRADEDUDEDLGPROC$QUIUSUSL'
RAFT_PROC = '@RAFTDLGPROC$QUIUSUSL'
LOCAL_WND_PROC = '@MainWindow@LocalWndProc$quiuil'
ABOUT_PROC = '@ABOUTDLGPROC$QUIUSUSL'
ABOUT_RANDOM = '@random$qi'
LAST_LANDMARK = '@CUserGame@GetLastLandmark$qv'
GUIDE_PROC = '@GUIDEDLGPROC$QUIUSUSL'
GUIDE_INDEX_PROC = '@GUIDEINDEXDLGPROC$QUIUSUSL'
WILL_VALL_PROC = '@WILLVALLDLGPROC$QUIUSUSL'
DEATH_PROC = '@DEATHDLGPROC$QUIUSUSL'
EPITAPH_PROC = '@EPITAPHDLGPROC$QUIUSUSL'
TRADE_PROC = '@TRADEDLGPROC$QUIUSUSL'
TRADE_INIT = '@InitTradeDlg$quini'
TRADE_HANDLE = '@HandleTrade$quinst2'
TRADE_TABLE_BYTES = {TRADE_DUDE: 32, TRADE_PROC: 28}
TRADE_HANDLERS = (TRADE_DUDE, TRADE_PROC, TRADE_INIT, TRADE_HANDLE)


LINKED_FUNCTIONS = [
    ('hunting', '@CLandmark@GetAnimalFreq$qv', 3),
    ('hunting', '@CUserGame@GetLastHunt$qv', 0),
    ('hunting', '@AnimationObject@GetDepth$qv', 0),
    ('hunting', '@AnimationObject@GetDirection$qv', 0),
    ('hunting', '@AnimationObject@GetId$qv', 0),
    ('hunting', '@AnimationObject@GetLastTimeDrawn$qv', 0),
    ('hunting', '@AnimationObject@GetTicDelta$qv', 0),
    ('hunting', '@AnimationObject@SetLastTimeDrawn$qul', 0),
    ('hunting', '@AnimationObject@GetTransparentColor$qv', 0),
    ('hunting', '@Hunt@GetBulletsUsed$qv', 0),
    ('hunting', '@Hunt@GetPoundsShot$qv', 0),
    ('trailinfo', '@CUserGame@GetOccupationName$qv', 0),
    ('trailinfo', '@CUserGame@GetHealthWord$qs', 1),
    ('trailinfo', '@CUserGame@GetPace$qv', 0),
    ('trailinfo', '@CLandmark@GetTalkerBmpID$qs', 0),
    ('trailinfo', '@CLandmark@GetTalkerNameID$qs', 0),
    ('trailinfo', '@CLandmark@GetTalkerTextID$qs', 0),
    ('trailinfo', '@CLandmark@GetTalkerWaveID$qs', 0),
    ('trailinfo', '@CGrave@GetName$qnzc', 1),
    ('trailinfo', '@CGrave@GetEpitaph$qnzc', 1),
    ('trailinfo', '@CLandmark@GetRiverWidth$qv', 3),
    ('trailinfo', '@CLandmark@GetRiverDepth$qv', 3),
    ('trailinfo', '@CUserGame@GetGroupHealthID$qv', 0),
    ('dialognum', '@atoi$qnxzc', 1),
    ('gameitems', '@CUserGame@GetName$qs', 0),
    ('gameitems', '@CUserMessage@SetSupply$qnzc', 0),
    ('gameitems', '@CUserGame@GetClothing$qv', 0),
    ('gameitems', '@CUserGame@GetBullets$qv', 0),
    ('gameitems', '@CUserGame@GetWheels$qv', 0),
    ('gameitems', '@CUserGame@GetAxles$qv', 0),
    ('gameitems', '@CUserGame@GetTongues$qv', 0),
    ('gameitems', '@CUserGame@SetOxen$qs', 3),
    ('gameitems', '@CUserGame@SetClothing$qs', 0),
    ('gameitems', '@CUserGame@SetBullets$qs', 0),
    ('gameitems', '@CUserGame@SetWheels$qs', 1),
    ('gameitems', '@CUserGame@SetAxles$qs', 1),
    ('gameitems', '@CUserGame@SetTongues$qs', 1),
    ('gameitems', '@CUserGame@GetFood$qv', 0),
    ('gameitems', '@CUserGame@SetFood$qs', 0),
    ('gameitems', '@CUserGame@GetMoney$qv', 0),
    ('health', '@CUserGame@SetMoney$ql', 0),
    ('health', '@CUserGame@GetPerishableFood$qv', 0),
    ('health', '@CUserGame@SetPerishableFood$qs', 0),
    ('health', '@CUserGame@SetHealthCondition$qss', 0),
    ('health', '@CSimTime@GetDate$qv', 0),
    ('health', '@CUserGame@GetSickOx$qv', 0),
    ('health', '@CUserGame@SetSickOx$qi', 0),
    ('landdata', '@CLandmark@InitData$qs', 9),
    ('landdata', '@CLandmark@GetSceneID$qv', 12),
    ('landdata', '@CLandmark@JounalEntry$qv', 27),
    ('trade', TRADE_DUDE, 138),
    ('trade', TRADE_PROC, 65),
    ('trade', TRADE_INIT, 148),
    ('trade', TRADE_HANDLE, 18),
    ('trdmodel', '@SETUPTRADE$QSS', 88),
    ('trdmodel', '@GETTRADERBMP$QV', 3),
    ('trdmodel', '@GETTRADERTEXT$QV', 3),
    ('trdmodel', '@DOTRADE$QV', 13),
    ('about', ABOUT_PROC, 265),
    ('about', ABOUT_RANDOM, 1),
    ('guide', GUIDE_PROC, 299),
    ('guide', '@InitGuideBookPage$quii', 18),
    ('guide', GUIDE_INDEX_PROC, 101),
    ('willvall', WILL_VALL_PROC, 113),
    ('ident', '@DisplayIdent$qui', 21),
    ('whoami', WHO_AM_I, 99),
    ('whoami', '@GetWhoAmIInfo$qui', 29),
    ('whoami', '@InitWhoAmIDlg$qui', 58),
    ('whoami', '@PaintWhoAmIDlg$qui', 32),
    ('whoami', WHO_AM_I_EXPLAIN, 127),
    ('oregon', SIM_SPEED_PROC, 25),
    ('oregon', HUNT_TIME_PROC, 27),
    ('oregon', HUNT_RESULTS_PROC, 64),
    ('oregon', '@PaintHuntResultsDlg$quin15HuntResultsInfo', 69),
    ('oregon', '@CHECKGAMESAVEDLGPROC$QUIUSUSL', 13),
    ('oregon', '@Main@MessageLoop$qv', 17),
    ('oregon', '@MainWindow@BuildHuntResultsMsg$qn15HuntResultsInfo', 67),
    ('mainwin', '@MainWindow@CallHelp$qv', 2),
    ('mainwin', '@MainWindow@CheckGameSave$qv', 11),
    ('mainwin', '@MainWindow@CheckLogSave$qv', 7),
    ('mainwin', '@MainWindow@CheckScore$qv', 0),
    ('mainwin', '@MainWindow@CheckVideoMode$qv', 7),
    ('mainwin', '@MainWindow@CleanupChildren$qv', 9),
    ('mainwin', '@MainWindow@CreateBrushes$qv', 13),
    ('mainwin', '@MainWindow@CreateMainWindow$qv', 16),
    ('mainwin', '@MainWindow@InitPalette$qv', 23),
    ('winframe', '@MainWindow@LoadFrame$qv', 9),
    ('winframe', '@MainWindow@LoadSplash$qv', 3),
    ('winframe', LOCAL_WND_PROC, 240),
    ('winframe', '@MainWindow@$bctr$qv', 53),
    ('winframe', '@MainWindow@$bdtr$qv', 28),
    ('winpaint', '@MainWindow@Paint$qv', 13),
    ('winpaint', '@MainWindow@Register$qv', 13),
    ('winpaint', '@MainWindow@SetupFonts$qv', 14),
    ('travel', '@IsAtLandmark$qv', 1),
    ('travel', '@TravelClass@Animate$qui', 14),
    ('travel', '@TravelClass@ArrivedAtLandmark$qui', 18),
    ('travel', '@TravelClass@ChangePace$quiii', 4),
    ('travel', '@TravelClass@ChangeRations$quiii', 4),
    ('travel', '@TravelClass@CheckContinue$qui', 31),
    ('travel', '@TravelClass@CheckLocation$quini', 12),
    ('travel', '@TravelClass@Cleanup$qv', 9),
    ('travel', '@TravelClass@Continue$qui', 27),
    ('travel', '@TravelClass@ContinueFromLandmark$qui', 22),
    ('travel', '@TravelClass@ContinueOnTrail$quiii', 29),
    ('travel', '@TravelClass@CycleColors$qv', 0),
    ('travel', '@TravelClass@Display$quiui', 24),
    ('travel', '@TravelClass@DisplayOxBoxCondition$qui', 10),
    ('travel', '@TravelClass@DisplayTherm$qui', 38),
    ('travel', '@TravelClass@DisplayWeather$qui', 22),
    ('travel', '@TravelClass@DoDrop$qui', 38),
    ('travel', '@TravelClass@DoGuideBook$quii', 10),
    ('travel', '@TravelClass@DoPace$qui', 54),
    ('travel', '@TravelClass@DoRations$qui', 40),
    ('travel', '@TravelClass@DoRest$qui', 28),
    ('travel', '@TravelClass@DoStatus$qui', 13),
    ('travel', '@TravelClass@DoTalk$qui', 10),
    ('travel', '@TravelClass@DoTrade$qui', 14),
    ('travel', '@TravelClass@DrawBtnDim$quiui', 18),
    ('travel', '@TravelClass@DrawBtnDown$quiui', 18),
    ('travel', '@TravelClass@DrawBtnUp$quiui', 18),
    ('travel', '@TravelClass@EnableButton$quiii', 3),
    ('travel', '@TravelClass@EstimateDistance$qnit1', 9),
    ('travel', '@TravelClass@GetRoute$qui', 10),
    ('travel', '@TravelClass@HandleRiverCrossingResults$qui', 32),
    ('travel', TRAVEL_INIT, 146),
    ('travel', TRAVEL_CROSSING, 100),
    ('travel', TRAVEL_DLG, 364),
    ('travel', TRAVEL_COMMAND, 192),
    ('travel', '@TravelClass@OnTheTrail$qv', 4),
    ('travel', '@TravelClass@RestAtLandmark$qui', 1),
    ('travel', '@TravelClass@Resume$qui', 10),
    ('travel', '@TravelClass@SetButtons$quii', 58),
    ('travel', '@TravelClass@SetTunes$qui', 12),
    ('travel', '@TravelClass@Stop$qui', 7),
    ('travel', '@TravelClass@Suspend$qui', 2),
    ('travel', '@TravelClass@Update$qui', 21),
    ('travel', '@TravelClass@UpdateConditions$qui', 143),
    ('travel', '@TravelClass@UpdateHalfDay$qui', 1),
    ('travel', '@TravelClass@UpdateHalfNight$qui', 5),
    ('travel', '@TravelClass@UpdateRiverCrossing$qui', 6),
    ('travel', '@TravelClass@UpdateTicCounts$qv', 15),
    ('travel', '@TravelClass@UpdateWaitDay$qui', 22),
    ('travel', '@TravelClass@WaitAtRiver$qui', 2),
    ('travel', '@DrawBtn$quin17tagDRAWITEMSTRUCTui', 13),
    ('travel', '@InitTravelDlg$qui', 73),
    ('travel', '@PaintTravelDlg$qui', 10),
    ('usergame', '@CSimTime@NextDay$qv', 4),
    ('usergame', '@CSimTime@FormatDate$qv', 10),
    ('usergame', '@CSimTime@InitMonth$qs', 0),
    ('usergame', '@CUserGame@$bctr$qv', 7),
    ('usergame', '@CUserGame@GameOK$qv', 6),
    ('usergame', '@CUserGame@GetWagonWeight$qv', 0),
    ('usergame', '@CUserGame@GetWagonWeightStr$qv', 0),
    ('usergame', '@CUserGame@GetVictim$qv', 4),
    ('usergame', '@CUserGame@InitMonth$qs', 12),
    ('usergame', '@CUserGame@InitOccupation$qs', 13),
    ('usergame', '@CUserGame@InitNames$qv', 6),
    ('usergame', '@CUserGame@UpdateLandmark$qs', 13),
    ('usergame', '@CUserGame@PeopleCount$qv', 1),
    ('usergame', '@CUserGame@UpdateWeather$qv', 24),
    ('usergame', '@CUserGame@UpdateFood$qv', 1),
    ('usergame', '@CUserGame@UpdateMiles$qi', 3),
    ('usergame', '@CUserGame@UpdatePartyHealth$qv', 8),
    ('usergame', '@CUserGame@ANewDay$qi', 8),
    ('usergame', '@CUserGame@NewGame$qv', 7),
    ('usergame', '@CUserGame@Arrived$qv', 0),
    ('usergame', '_InitGameData', 34),
    ('usergame', '_CleanupGameData', 18),
    ('usergame', '@CUserGame@GetHealthCondition$qs', 0),
    ('usergame', '@CUserGame@SetName$qsnzc', 1),
    ('usergame', '@CLandmark@GetNextLandmark$qs', 0),
    ('usergame', '@CLandmark@GetDistance$qs', 0),
    ('usergame', '@CLandmark@GetZone$qv', 0),
    ('usergame', '@CSimTime@GetMonth$qv', 0),
    ('usergame', '@CUserGame@GetRations$qv', 0),
    ('usergame', '@CUserGame@DowngradeWagonCondition$qss', 0),
    ('usergame', '@CUserGame@GetNextLandmark$qv', 0),
    ('usergame', '@CUserGame@GetWagonCondition$qv', 0),
    ('usergame', '@CUserGame@GetTotalFood$qv', 0),
    ('usergame', '@CUserGame@GetOxen$qv', 0),
    ('usergame', '@CUserGame@UpgradeWagonCondition$qs', 0),
    ('usergame', '@CUserMessage@GetFinishedMessage$qs', 0),
    ('usergame', '@randomize$qv', 2),
    ('shopinfo', '@CLandmark@GetName$qs', 0),
    ('shopinfo', '@CLandmark@GetCost$qss', 1),
    ('shopinfo', '@CLandmark@GetStoreBmpID$qv', 0),
    ('intro', INTRO_PROC, 143),
    ('welcome', WELCOME_PROC, 114),
    ('welcome', '@InitWelcomeDlg$qui', 57),
    ('strtdate', START_DATE_PROC, 134),
    ('strtdate', '@InitStartDateDlg$qui', 88),
    ('store', STORE_PROC, 123),
    ('store', '@FillStoreFields$quii', 120),
    ('store', STORE_INFO, 238),
    ('store', '@InitStoreDlg$quii', 43),
    ('store', '@MapStoreControls$quii', 104),
    ('store', '@UpdateStoreTotals$qui', 14),
    ('store', STORE_EXPLAIN, 128),
    ('trvdlg', ROUTE_PROC, 117),
    ('trvdlg', STATUS_PROC, 67),
    ('trvdlg', '@InitPartyStatusDlg$qui', 36),
    ('trvdlg', '@UpdatePartyStatusDlg$qui', 256),
    ('trvdlg', REST_PROC, 112),
    ('trvdlg', '@DROPDLGPROC$QUIUSUSL', 72),
    ('trvdlg', '@InitDropDlg$quin8DropInfo', 146),
    ('trvdlg', '@DropErrorMessage$quiui', 11),
    ('trvdlg', '@GetDropChoice$quin8DropInfo', 93),
    ('trvdlg', RATIONS_PROC, 138),
    ('trvdlg', PACE_PROC, 138),
    ('trvdlg', TALK_PROC, 164),
    ('eventdlg', EVENT_PROC, 108),
    ('eventdlg', INIT_EVENT, 134),
    ('eventdlg', PAINT_EVENT, 30),
    ('method', METHOD_PROC, 207),
    ('methodex', METHOD_HELP, 84),
    ('options', '@MainWindow@SetupGameConfig$qv', 71),
    ('delay', '@CUserMessage@UpdatePronouns$qs', 24),
    ('delay', '@CUserMessage@SetDelay$qs', 4),
    ('delay', FILL_MESSAGE, 35),
    ('menus', '@MainWindow@ProcessEditMenu$quil', 8),
    ('menus', '@MainWindow@ProcessFileMenu$quil', 47),
    ('menus', '@MainWindow@ProcessGameMenu$quil', 37),
    ('menus', '@MainWindow@ProcessHelpMenu$quil', 16),
    ('menus', '@MainWindow@SetMenus$qui', 82),
    ('center', '@CenterX$qm7tagRECT', 0),
    ('center', '@CenterY$qm7tagRECT', 0),
    ('center', '@Width$qm7tagRECT', 0),
    ('center', '@Height$qm7tagRECT', 0),
    ('huntgame', '@Hunt@$bctr$qv', 65),
    ('huntgame', '@Hunt@$bdtr$qv', 27),
    ('huntgame', '@Hunt@AnimalChance$qi', 22),
    ('huntgame', '@Hunt@AddAnimal$qv', 33),
    ('huntgame', '@Hunt@InsertObject$qi', 6),
    ('huntgame', '@Hunt@RemoveObject$qi', 1),
    ('huntgame', '@Hunt@Background$qv', 22),
    ('huntgame', '@Hunt@CheckAnimalBounds$qi', 41),
    ('huntgame', '@Hunt@CheckWater$qi', 1),
    ('huntgame', '@Hunt@MoveAnimal$qui', 97),
    ('huntgame', '@Hunt@RefreshObjects$quii', 4),
    ('huntgame', '@Hunt@EraseBullet$quii', 4),
    ('huntgame', '@Hunt@MoveBullet$qui', 14),
    ('huntgame', '@Hunt@FireGun$qv', 24),
    ('huntgame', '@Hunt@CheckHit$qv', 32),
    ('huntgame', '@Hunt@HuntMessageLoop$qui', 11),
    ('huntgame', '@HUNTDLGPROC$QUIUIUIL', 82),
    ('huntgame', '@InitHuntDlg$qui', 32),
    ('huntgame', '@PaintHuntDlg$qui', 10),
    ('rafting', '@Rafting@$bctr$qv', 52),
    ('rafting', '@Rafting@$bdtr$qv', 17),
    ('rafting', '@Rafting@MoveLittleRaft$qui', 9),
    ('rafting', '@Rafting@AddRock$qv', 8),
    ('rafting', '@Rafting@MoveRocks$qui', 22),
    ('rafting', '@Rafting@CheckHit$qui', 7),
    ('rafting', '@Rafting@RaftMessageLoop$qui', 38),
    ('rafting', RAFT_PROC, 76),
    ('rafting', '@InitRaftDlg$qui', 19),
    ('rafting', '@Rafting@RefreshObjects$quii', 4),
    ('rafting', '@Rafting@MoveRaft$quii', 8),
    ('rafting', '@Rafting@MoveCliffs$qui', 3),
    ('rivmodel', '@SETUPRIVERCROSSING$QUIS', 74),
    ('rivmodel', '@LoseSupplies$qsn11CSupplyList', 37),
    ('rivmodel', '@LoseOxen$qsn11CSupplyList', 7),
    ('rivmodel', '@LosePeople$qsn11CSupplyList', 5),
    ('rivmodel', '@DoFord$qv', 47),
    ('rivmodel', '@DoCaulk$qv', 20),
    ('rivmodel', '@DoFerry$qv', 8),
    ('rivmodel', '@DORIVERCROSSING$QUI', 15),
    ('rivmodel', '@CLandmark@GetRiverDifficulty$qv', 3),
    ('rivmodel', '@CLandmark@GetLandmarkID$qv', 0),
    ('toggle', '@MainWindow@ToggleItem$qii', 5),
    ('toggle', '@MainWindow@ToggleMusic$qv', 22),
    ('toggle', '@MainWindow@ToggleSound$qv', 21),
    ('startup', '@WNDPROC$QUIUIUIL', 3),
    ('startup', '@FIND_PREV_WND$QUIL', 3),
    ('startup', 'WINMAIN', 31),
    ('startup', '@CUserGame@SetLastHunt$qs', 0),
    ('startup', '@Window@Show$qi', 1),
    ('startup', '@GetPointer$qui', 1),
    ('startup', '@SetPointer$quin6Window', 1),
    ('mciwrap', '@CloseMidi$qv', 10),
    ('mciwrap', '@OpenMidi$quinzc', 31),
    ('mciwrap', '@PlayMidi$qul', 25),
    ('mciwrap', '@StopMidi$qv', 13),
    ('mciwrap', '@CloseMCI$qv', 11),
    ('mciwrap', '@OpenMCI$quinzc', 51),
    ('mciwrap', '@PlayMCI$qv', 14),
    ('mciwrap', '@StopMCI$qv', 11),
    ('trvbox', '@LandmarkDisplay@$bctr$quiuiui', 19),
    ('trvbox', '@LandmarkDisplay@$bdtr$qv', 2),
    ('trvbox', '@LandmarkDisplay@Display$quiui', 3),
    ('trvbox', '@LandmarkDisplay@Hide$qv', 1),
    ('trvbox', '@LandmarkDisplay@PlayTune$qui', 21),
    ('trvbox', '@LandmarkDisplay@Set$quiuii', 6),
    ('trvbox', '@MapClass@Display$quiuii', 2),
    ('trvbox', '@MapClass@DrawPathPoint$quiii', 2),
    ('trvbox', '@MapClass@$bctr$quiui', 22),
    ('trvbox', '@MapClass@$bdtr$qv', 11),
    ('trvbox', '@MapClass@SetPath$qv', 16),
    ('trvbox', '@MapClass@Update$quii', 6),
    ('trvbox', '@TrottyOxClass@AnimateOx$quiul', 6),
    ('trvbox', '@TrottyOxClass@Display$quiululiii', 13),
    ('trvbox', '@TrottyOxClass@DisplayLandmark$quiuli', 7),
    ('trvbox', '@TrottyOxClass@DisplayOx$quiululiii', 11),
    ('trvbox', '@TrottyOxClass@DisplayRandomEvent$quii', 26),
    ('trvbox', '@TrottyOxClass@DisplayWagonCondition$qui', 26),
    ('trvbox', '@TrottyOxClass@GetGroundBrush$qui', 3),
    ('trvbox', '@TrottyOxClass@GetSkyBrush$qui', 3),
    ('trvbox', '@TrottyOxClass@$bctr$quiuiui', 38),
    ('trvbox', '@TrottyOxClass@$bdtr$qv', 13),
    ('trvbox', '@TrottyOxClass@SetLandmark$quiui', 6),
    ('trvbox', '@TrottyOxClass@UpdateLandmark$quli', 8),
    ('trvbox', '@TrottyOxClass@UpdateColors$qi', 31),
    ('trvbox', '@TrottyOxClass@WeatherMask$quiui', 0),
    ('riverani', '@RiverCrossClass@Animate$quiul', 10),
    ('riverani', '@RiverCrossClass@Display$quiul', 2),
    ('riverani', '@RiverCrossClass@MoveDebris$qul', 5),
    ('riverani', '@RiverCrossClass@MoveFerryBreak$qul', 13),
    ('riverani', '@RiverCrossClass@MoveFerryOK$qul', 0),
    ('riverani', '@RiverCrossClass@MoveFloatOK$qul', 0),
    ('riverani', '@RiverCrossClass@MoveFloatTip$qul', 9),
    ('riverani', '@RiverCrossClass@MoveFordOK$qul', 6),
    ('riverani', '@RiverCrossClass@MoveFordSink$qul', 16),
    ('riverani', '@RiverCrossClass@MoveWagon$qul', 1),
    ('river', '@RiverCrossClass@ShowWagon$quiul', 0),
    ('river', '@RiverCrossClass@RefreshObject$quii', 4),
    ('riverobj', '@RiverCrossClass@$bctr$quisi', 56),
    ('riverobj', '@RiverCrossClass@$bdtr$qv', 33),
    ('riverobj', RIVER_SETUP, 12),
    ('river', '@RiverCrossClass@SinkSound$qv', 11),
    ('river', '@RiverCrossClass@Stop$qv', 4),
    ('graves', '@CGrave@$bctr$qv', 1),
    ('graves', '@CGrave@GraveSetting$qv', 15),
    ('graves', '@CGrave@LoadGrave$qv', 27),
    ('graves', '@CGrave@SaveGrave$qnzc', 45),
    ('graves', '@CGrave@GraveToday$qv', 15),
    ('graves', LAST_LANDMARK, 0),
    ('loadsave', '@LoadGame$qui', 54),
    ('loadsave', '@GetLogSize$qv', 13),
    ('loadsave', '@checkdiskspace$quil', 8),
    ('loadsave', '@SaveGame$qui', 43),
    ('loadsave', '@ExportLog$qui', 32),
    ('log', '@NewGlobalLogBuf$qv', 12),
    ('log', '@LogClass@AddEntry$qnzc', 33),
    ('log', '@LogClass@$bctr$quiuiui', 41),
    ('log', '@LogClass@ReadLog$qnzc', 1),
    ('log', '@DeleteGlobalLogBuf$qv', 6),
    ('log', '@LogClass@HandleOverflow$qv', 13),
    ('log', '@LogClass@Display$qui', 2),
    ('log', '@LogClass@$bdtr$qv', 11),
    ('log', '@LogClass@ResetCaret$qv', 2),
    ('log', '@LOGWNDPROC$QUIUIUIL', 13),
    ('log', '@LogClass@MakeSpace$qui', 11),
    ('evtbase', '_raftaccident', 45),
    ('evtbase', '@CRandomEvent@$bctr$qv', 2),
    ('evtbase', '@CRandomEvent@$bctr$qs', 9),
    ('rndevent', '@CRandomEvent@DoDelay$qs', 8),
    ('rndevent', '@CRandomEvent@CopyDefaults$qv', 22),
    ('rndevent', '@CRandomEvent@DoEvent$qv', 3),
    *(('rndevent', f'@{cls}@DoEvent$qv', count) for cls, count, _ in EVENT_HANDLERS),
    ('rndevent', '@FixWagonPart$qn12CRandomEventss', 19),
    ('rndevent', '@CBrokenAxle@DoEvent$qv', 12),
    ('rndevent', '@CBrokenTongue@DoEvent$qv', 12),
    ('rndevent', '@CBrokenWheel@DoEvent$qv', 12),
    ('rndevent', '@CWellAgain@SetPending$qi', 1),
    ('rndevent', '@CDeath@SetPending$qi', 1),
    ('rndevent', '_cleanupevents', 3),
    ('rndevent', '@Trigger$qs', 1),
    ('rndevent', '_SetEvent', 3),
    ('rndevent', '_ClearEvent', 3),
    ('rndevent', '@BreakAPart$qv', 1),
    ('rndevent', '@SETWELLEVENT$QS', 4),
    ('rndevent', '@SETDROWNINGEVENT$QS', 4),
    ('rndevent', '@CUserGame@GetHealthCounter$qs', 0),
    ('rndevent', '@CUserGame@SetHealthCounter$qss', 0),
    ('rndevent', '_DaysEvents', 95),
    ('rndevent', '_GenerateRandomEvents', 21),
    ('rndevent', '@CRandomEvent@TellTheUser$qv', 6),
    ('rndevent', '_initevents', 3 * len(EVENT_CLASSES)),
    ('rndevent', '@CRandomEvent@GetPending$qv', 0),
    ('rndevent', '@CRandomEvent@GetTime$qv', 0),
    ('rndevent', '@CRandomEvent@IsTravelEvent$qv', 0),
    ('rndevent', '@CRandomEvent@SetPending$qi', 0),
    ('rndevent', '@CUserGame@GetRestingDays$qv', 0),
    ('rndevent', '@CUserGame@SetWeather$qs', 0),
    ('rndevent', '@CUserGame@SetAccumsnow$qs', 0),
    ('rndevent', '@CUserGame@SetHealthRisk$qs', 0),
    ('rndevent', '@CUserGame@GetOccupation$qv', 0),
    ('rndevent', '@CUserGame@GetAccumrain$qv', 0),
    ('rndevent', '@CUserGame@SetAccumrain$qs', 0),
    ('rndevent', '@CUserGame@MilesToNextLandmark$qv', 0),
    ('rndevent', '@CLandmark@GetLandmarkType$qv', 0),
    ('rndevent', '@CUserGame@GetGroupHealth$qv', 0),
    ('rndevent', '@CUserGame@SetGroupHealth$qs', 0),
    ('rndevent', '@CUserGame@GetTemperature$qv', 0),
    # Each derived constructor references operator new, its base constructor and its
    # vtable. CDeath and CWellAgain also clear arrays with memset.
    *(('rndevent', f'@{cls}@$bctr$qui', 4 if cls in ('CDeath', 'CWellAgain') else 3)
      for cls in EVENT_CLASSES),
    ('legends', '@LegendList@AddScore$qnzcl', 9),
    ('legends', '@LegendList@Delete$qi', 2),
    ('legends', '@LegendList@$bctr$qv', 2),
    ('legends', '@LegendList@Load$qv', 18),
    ('legends', '@LegendList@Restore$qv', 8),
    ('legends', '@LegendList@Save$qv', 18),
    ('legends', '@DrawLegendItem$quin17tagDRAWITEMSTRUCT', 19),
    ('legends', '@InitLegendDlg$qui', 27),
    ('legends', '@LEGENDDLGPROC$QUIUSUSL', 15),
    ('msginit', MESSAGE_CTOR, 1),
    ('msginit', '@CSupplyList@FillInSupplies$qnzc', 13),
    ('msginit', MESSAGE_INIT, 1),
    ('otctrl', '@RaisedPanel@LoadRes$quiui', 5),
    ('otctrl', '@RaisedPanel@$bctr$qv', 2),
    ('otctrl', '@RaisedPanel@$bctr$quiui', 2),
    ('otctrl', '@RaisedPanel@$bctr$qiiii', 1),
    ('otctrl', '@DIBObj@$bctr$qv', 1),
    ('otctrl', '@DIBObj@$bctr$quiui', 2),
    ('otctrl', '@DIBObj@$bdtr$qv', 5),
    ('otctrl', '@DIBObj@Display$quiii', 3),
    ('otctrl', '@DIBObj@LoadDIB$quiuiiiii', 9),
    ('otctrl', '@DIBObj@LoadRes$quiui', 5),
    ('otctrl', '@RaisedPanel@Display$qui', 30),
    ('aniobj', '@Image@$bctr$quiuiuiui', 6),
    ('aniobj', '@Image@$bdtr$qv', 5),
    ('aniobj', '@Image@DrawImage$quiuiui', 1),
    ('aniobj', '@AnimationObject@$bctr$qv', 3),
    ('aniobj', '@AnimationObject@$bdtr$qv', 3),
    ('aniobj', '@AnimationObject@DrawAnimationObject$quim5Imageupzc', 1),
    ('aniobj', '@AnimationObject@InitFrameBits$qv', 0),
    ('anirows', CLEAR_OFFSCREEN, 4),
    ('anirows', COPY_OBJECT, 0),
    ('anirows', '@AnimationObject@GetPixel$qii', 1),
    ('rafting', '@PaintRaftDlg$quin7Rafting', 6),
    ('death', DEATH_PROC, 154),
    ('death', EPITAPH_PROC, 130),
    ('score', SCORE_PROC, 74),
    ('score', SCORE_INIT, 297),
    ('title', TITLE_PROC, 105),
    ('title', TITLE_LEGENDS, 28),
    ('title', TITLE_INIT, 51),
    ('title', TITLE_PAINT, 40),
    ('title', '@Toggle$quin12TitleDlgInfo', 6),
    ('supply', '@CSupplyList@$bctr$qv', 1),
    ('supply', '@CSupplyList@SomethingThere$qv', 0),
    ('supply', '@CSupplyList@AddToWagon$qv', 69),
    ('supply', '@CSupplyList@TakeFromWagon$qv', 111),
    ('supply', '@CSupplyList@CantCarry$qss', 29),
    ('gendlg', '@FilterChars$quiui', 12),
    ('gendlg', '@GetLastDlgLoc$qnzcn7tagRECT', 21),
    ('gendlg', '@MapDlgControl$quiiii', 11),
    ('gendlg', '@MapDlg$quiuiii', 8),
    ('gendlg', '@SaveLastDlgLoc$qnzcn7tagRECT', 6),
    ('gendlg', '@SetDlgControl$quiiii', 13),
    ('gendlg', '@ShowModalDialog$quiuinqv$iuil', 6),
    ('gendlg', '@OTMSGBOXPROC$QUIUSUSL', 115),
    ('gendlg', '@OTMessageBox$quinxzct2ui', 12),
]


def check(condition, message):
    if not condition:
        raise ValueError(message)


def digest(data):
    return sha256(data).hexdigest()


def word(data, offset):
    return struct.unpack_from('<H', data, offset)[0]


def omf_records(data):
    """Read the checked 16-bit OMF variant produced by BCC for these units."""
    cursor = 0
    while cursor < len(data):
        kind, length = struct.unpack_from('<BH', data, cursor)
        end = cursor + 3 + length
        check(length and end <= len(data), 'Truncated OMF record')
        check(sum(data[cursor:end]) % 256 == 0, 'Bad OMF record checksum')
        yield kind, data[cursor + 3:end - 1]
        cursor = end
        if kind == 0x8a:  # MODEND
            check(cursor == len(data), 'Trailing records after MODEND')
            return
    raise ValueError('No OMF MODEND')


# Original type, size and field offsets accessed by the MCIWRAP routines.
MCI_BSS = {
    '_mci_gen':        ('tagMCI_GENERIC_PARMS',    4, (0,)),
    '_mci_play':       ('tagMCI_PLAY_PARMS',      12, (0, 4, 8)),
    '_mci_status':     ('tagMCI_STATUS_PARMS',    16, (0, 4, 8)),
    '_mci_open':       ('tagMCI_WAVE_OPEN_PARMS', 24, (0, 4, 8, 12, 14)),
    '_midi_gen':       ('tagMCI_GENERIC_PARMS',    4, (0,)),
    '_midi_play':      ('tagMCI_PLAY_PARMS',      12, (0, 4)),
    '_midi_status':    ('tagMCI_STATUS_PARMS',    16, (0, 4, 8)),
    '_midi_open':      ('tagMCI_OPEN_PARMS',      20, (0, 4, 8, 12, 14)),
    '_midi_playing':   ('int16',                   2, (0,)),
    '_midi_available': ('int16',                   2, (0,)),
    '_mci_playing':    ('int16',                   2, (0,)),
}


# Each entry describes one complete OMF DATA or BSS segment. The module,
# original DGROUP start, name, size and type are independent TD evidence.
# C publics begin with an underscore and static class members with an @.
# The other names are file-local.
# Field offsets constrain the fixups allowed from the compiled unit.
OWNED_SEGMENTS = {
    ABOUT_PROC: {
        3: ('ABOUT', 0x2704, [
            ('which_credit', 'int16', 2, (0,)),
            ('played_bloop', 'int16', 2, (0,)),
            ('buffalo_guy', 'AnimationObject far *', 4, (0, 2)),
            ('back', 'Image far *', 4, (0, 2)),
            ('hoffscreen', 'uint16', 2, (0,)),
            ('offscreen', 'signed char huge *', 4, (0, 2)),
            ('hbuf', 'uint16', 2, (0,)),
            ('buf', 'signed char huge *', 4, (0, 2)),
        ]),
    },
    STORE_PROC: {
        2: ('STORE', 0x07e2, [('slist', 'CSupplyList far *', 4, (0, 2))]),
        3: ('STORE', 0x2cc6, [('dlgProc', 'function returning int16 far *', 4, (0, 2))]),
    },
    TRADE_DUDE: {
        2: ('TRADE', 0x0b28, [('lastTradeItem', 'int16', 2, (0,))]),
    },
    EVENT_PROC: {
        3: ('TRVDLG', 0x2d26, [
            ('_hSoundRes', 'uint16', 2, (0,)),
            ('_sndRes', 'signed char far *', 4, (0, 2)),
        ]),
    },
    WHO_AM_I: {
        3: ('WHOAMI', 0x2cc2, [('dlgProc', 'function returning int16 far *', 4, (0, 2))]),
    },
    '@SETUPTRADE$QSS': {
        2: ('TRDMODEL', 0x0af8, [('dealdone', 'int16', 2, (0,))]),
        3: ('TRDMODEL', 0x2cce, [
            ('userwant', 'int16', 2, (0,)),
            ('userqty', 'int16', 2, (0,)),
            ('traderwant', 'int16', 2, (0,)),
            ('traderqty', 'int16', 2, (0,)),
            ('ItemAndQty', 'signed char[40]', 40, (0,)),
            ('exchangename', 'signed char[40]', 40, (0,)),
        ]),
    },
    INTRO_PROC: {
        3: ('INTRO', 0x2702, [('current_item', 'int16', 2, (0,))]),
    },
    '@FilterChars$quiui': {
        2: ('GENDLG', 0x0396, [
            ('defaultStr', 'signed char[8]', 8, (0,)),
            ('theResult', 'int16', 2, (0,)),
        ]),
        3: ('GENDLG', 0x2cb6, [
            ('theText', 'signed char far *', 4, (0, 2)),
            ('theTitle', 'signed char far *', 4, (0, 2)),
            ('theStyle', 'uint16', 2, (0,)),
            ('theJustify', 'uint16', 2, (0,)),
        ]),
    },
    '@SETUPRIVERCROSSING$QUIS': {
        3: ('RIVMODEL', 0x2d2e, [
            ('_crossinganimation', 'int16', 2, (0,)),
            ('crossingmethod', 'int16', 2, (0,)),
            ('safetyfactor', 'int16', 2, (0,)),
            ('delaydays', 'int16', 2, (0,)),
        ]),
    },
    '@LegendList@AddScore$qnzcl': {
        2: ('LEGENDS', 0x053c, [
            ('@LegendList@iniSectionName', 'signed char[16]', 16, (0,)),
            ('@LegendList@iniEntryName', 'signed char[8]', 8, (0, 6)),
        ]),
    },
    MESSAGE_CTOR: {
        3: ('USERMSG', 0x2722, [
            ('_usermessage', 'CUserMessage', 910, (0,)),
            ('supplylist', 'signed char[320]', 320, (0,)),
        ]),
    },
    '@CUserGame@GetAccumsnow$qv': {
        2: ('LANDMARK', 0x0196, [('_landmark', 'CLandmark far *', 4, ())]),
    },
    GUIDE_PROC: {
        3: ('GB', 0x2d2c, [('current_item', 'int16', 2, (0,))]),
    },
    TITLE_PROC: {
        2: ('TITLE', 0x05e6, [('showTitle', 'int16', 2, (0,))]),
    },
    '@CloseMidi$qv': {
        2: ('MCIWRAP', 0x03e8, [('no_sound', 'int16', 2, (0,))]),
    },
    '@LoadGame$qui': {
        2: ('LOADSAVE', 0x19e8, [('currentgamename', 'signed char[60]', 60, (0,))]),
    },
    '@NewGlobalLogBuf$qv': {
        2: ('LOG', 0x08e2, [
            ('_hLogBuf', 'uint16', 2, (0,)),
            ('_hLogWnd', 'uint16', 2, (0,)),
            ('_hLogEntries', 'uint16', 2, (0,)),
            ('BoxHeight', 'int16', 2, (0,)),
        ]),
        3: ('LOG', 0x2cca, [
            ('_DefEditWndProc', 'function returning int16 far *', 4, (0, 2)),
        ]),
    },
    '@CSimTime@NextDay$qv': {
        2: ('USERGAME', 0x00d0, [
            ('monthdays', 'int16[12]', 24, (0, 2)),
            ('_basecosts', 'int32[8]', 32, ()),
            ('GameFormatVersion', 'signed char[4]', 4, (0,)),
            ('Company', 'signed char[5]', 5, (0,)),
            ('GameName', 'signed char[29]', 29, (0,)),
            ('_usergame', 'CUserGame far *', 4, (0, 2)),
        ]),
        3: ('USERGAME', 0x271c, [
            ('lpWeather', 'int16 far *', 4, (0, 2)),
            ('hWeather', 'uint16', 2, (0,)),
        ]),
    },
    '_raftaccident': {
        2: ('RNDEVENT', 0x01c0, [
            ('_firstevent', 'int16', 2, (0,)),
            ('_lastevent', 'int16', 2, (0,)),
        ]),
    },
    '@CRandomEvent@DoDelay$qs': {
        3: ('RNDEVENT', 0x2bf0, [
            ('_events', 'CRandomEvent far *[35]', 140, range(0, 140, 2)),
            ('_currentevent', 'CurrentEvent', 26, range(0, 26, 2)),
            ('mainwind', 'uint16', 2, (0,)),
            ('_partname', 'signed char[30]', 30, (0,)),
        ]),
    },
    '@IsAtLandmark$qv': {
        3: ('TRAVEL', 0x2d36, [
            ('shutDown', 'int16', 2, (0,)),
            ('atLandmark', 'int16', 2, (0,)),
            ('traveling', 'TravelClass far *', 4, (0, 2)),
        ]),
    },
    '@CGrave@$bctr$qv': {
        2: ('GRAVES', 0x10e6, [
            ('_grave', 'CGrave far *', 4, ()),
        ]),
    },
    SIM_SPEED_PROC: {
        2: ('OREGON', 0x1c28, [
            ('@Main@hInstance', 'uint16', 2, (0,)),
            ('@Main@hSuppInst', 'uint16', 2, ()),
            ('@Main@hPrevInstance', 'uint16', 2, ()),
            ('@Main@hAccelerators', 'uint16', 2, (0,)),
            ('@Main@nCmdShow', 'int16', 2, ()),
            ('@Main@hPal', 'uint16', 2, (0,)),
            ('@Main@hBackBrush', 'uint16', 2, (0,)),
            ('@Main@hEditBrush', 'uint16', 2, ()),
            ('@Main@hNonModalDlg', 'uint16', 2, (0,)),
            ('@Main@hNonModalChild1', 'uint16', 2, (0,)),
            ('@Main@hNonModalChild2', 'uint16', 2, (0,)),
            ('@Main@hFont', 'uint16', 2, (0,)),
            ('@Main@hSmallFont', 'uint16', 2, ()),
            ('@Main@iniFileName', 'signed char far *', 4, (0, 2)),
            ('@Main@simSpeed', 'int16', 2, (0,)),
            ('@Main@huntTime', 'uint32', 4, (0,)),
            ('@Main@soundOn', 'int16', 2, ()),
            ('@Main@musicOn', 'int16', 2, ()),
            ('@Main@enableLegends', 'int16', 2, ()),
            ('@Main@enableEpitaphs', 'int16', 2, ()),
            ('@Main@newGameData', 'int16', 2, ()),
            ('@Main@newLogData', 'int16', 2, ()),
            ('@Main@working', 'int16', 2, ()),
            ('@Main@cdROMversion', 'int16', 2, ()),
            ('@MainWindow@szClassName', 'signed char[14]', 14, ()),
            ('@MainWindow@registered', 'int16', 2, ()),
        ]),
    },
    '@MainWindow@LoadFrame$qv': {
        3: ('OREGON', 0x2d3e, [
            ('_cyChar', 'int16', 2, ()),
            ('firstShop', 'int16', 2, (0,)),
            ('_video_256', 'int16', 2, ()),
        ]),
    },
    '@WNDPROC$QUIUIUIL': {
        3: ('OREGON', 0x2d44, [
            ('_exe_path', 'signed char[80]', 80, (0, 1)),
            *((name, kind, size, ()) for name, (kind, size, _) in MCI_BSS.items()),
            ('_prev_wnd', 'uint16', 2, (0,)),
            ('_find_prev_wndi', 'function returning int16 far *', 4, (0, 2)),
        ]),
    },
}


# In these objects string offsets include the preceding initialized words.
POOL_PREFIX = {module: sum(size for _, _, size, _ in entries)
               for layout in OWNED_SEGMENTS.values() if 2 in layout
               for module, _, entries in (layout[2],) if module in ('LOADSAVE', 'LOG', 'USERGAME', 'MCIWRAP', 'LEGENDS', 'TRDMODEL', 'TRADE', 'GENDLG', 'STORE', 'TITLE', 'GRAVES')}

# The standalone OREGON object contains 68 initialized bytes, then the
# dialog literals referenced by code, then the file name referenced by data.
POOL_PREFIX['OREGON'] = 68
OREGON_DIALOG_BYTES = 134
INI_TEXT = b'oregon.ini\0'

# A pointer into currentevent or events must address a field used by that
# routine, even when its value also falls inside another valid field.
CURRENT_EVENT_FIELDS = {
    '@CRandomEvent@CopyDefaults$qv': range(0, 24, 2),
    '@CRandomEvent@DoEvent$qv': (12, 14),
    '@CRandomEvent@TellTheUser$qv': (0,),
    '@CEatAnOx@DoEvent$qv': (20,),
    '@FixWagonPart$qn12CRandomEventss': (20,),
    '@CWagonFire@DoEvent$qv': (24,),
    '@CAbandonedWagon@DoEvent$qv': (24,),
    '@CIndianHelp@DoEvent$qv': (4,),
    '_GenerateRandomEvents': (24,),
}

EVENT_TABLE_FIELDS = {
    '_initevents': range(4, 140, 2),
    '@CSickOx@DoEvent$qv': (8, 10),
    '@CSickPerson@DoEvent$qv': (4, 6),
    '@SETWELLEVENT$QS': (12, 14),
    '@SETDROWNINGEVENT$QS': (4, 6),
    '_cleanupevents': (0, 2),
    '_SetEvent': (0, 2),
    '_ClearEvent': (0, 2),
    '@CDeath@DoEvent$qv': (16,),
    '_DaysEvents': (20, 22, 24, 26, 40, 42, 44, 46),
    '_GenerateRandomEvents': (0, 2),
}


def verify_module_constants(db, unit, obj):
    """Match constant names, scalar types and values in BC5 and the CD debug tables."""
    module, names = MODULE_CONSTANTS[unit]
    owner, = [m for m in db.modules[1:] if db.names[m[0]] == module]
    first, count = owner[2:4]
    locals_ = [record[2:] for kind, record in omf_records(obj)
               if kind == 0x88 and record.startswith(b'\x00\xe6')]
    constants = {}
    for i in range(first, first+count):
        symbol = db.symbol(i)
        name = symbol['name']
        if symbol['flags'] != 5 or name not in names:
            continue
        check(name not in constants and symbol['type_id'] in (4, 6, 10, 12),
              f'Invalid {module} constant {name}')
        # For a constant the two words are a value, not a storage address.
        value = symbol['value'] | symbol['segment'] << 16
        entry = bytes([len(name)]) + name.encode('ascii')
        entry += struct.pack('<BBI', symbol['type_id'], 5, value)
        check(sum(record.count(entry) for record in locals_) == 1,
              f'Wrong {module} constant {name}')
        constants[name] = dict(module=module, unit=unit, type=symbol['type'], value=value)
    check(len(constants) == len(names), f'Missing {module} constant')
    return constants


def omf_index(record, pos):
    """Read a one- or two-byte OMF index, with the high byte first."""
    check(pos < len(record), 'Missing OMF index')
    index = record[pos]
    if index < 128:
        return index, pos+1
    check(pos+1 < len(record), 'Truncated OMF index')
    return ((index & 127) << 8) | record[pos+1], pos+2


def storage_type(types, index, depth=0):
    """Decode just the BC5 type forms used by the recovered definitions."""
    scalar = {2: ('signed char', 1), 4: ('int16', 2), 6: ('int32', 4),
              10: ('uint16', 2), 12: ('uint32', 4)}
    if index in scalar:
        return scalar[index]
    check(depth < 3 and index in types, 'Missing OMF storage type')
    raw = types[index]
    check(raw, 'Empty OMF storage type')
    pos = 1 + raw[0]
    check(pos+3 <= len(raw), 'Invalid OMF storage type')
    size, kind = word(raw, pos), raw[pos+2]
    if raw == b'\x00\x00\x00\x23\x04\x05\x00':  # FARPROC's function type
        return 'function returning int16', 0
    if kind in (0x1e, 0x2e):  # struct or class
        return raw[1:pos].decode('ascii'), size
    child, _ = omf_index(raw, pos+3)
    name, width = storage_type(types, child, depth+1)
    if kind == 0x16 and size == 4:
        if raw == b'\x00\x04\x00\x16\x02\x01':
            return 'signed char huge *', size
        return name + ' far *', size
    check(kind == 0x1a and width and size % width == 0, 'Unexpected OMF storage type')
    return f'{name}[{size // width}]', size


# The C++ reconstruction gives these globals an owner. Require the exact
# member symbol in both the definition and every reference. Keep the
# original Borland public, size, type and address for the CD comparison.
MEMBER_PUBLICS = {
    '@Playback@exe_path': '_exe_path',
    '@Journal@hLogBuf': '_hLogBuf',
    '@Journal@hLogWnd': '_hLogWnd',
    '@Journal@hLogEntries': '_hLogEntries',
    '@Game@usergame': '_usergame',
    '@Route@landmark': '_landmark',
    '@StorePrices@basecosts': '_basecosts',
    '@Graveyard@grave': '_grave',
    '@Messages@usermessage': '_usermessage',
    '@Events@currentevent': '_currentevent',
    '@EventRange@firstevent': '_firstevent',
    '@EventRange@lastevent': '_lastevent',
    '@RiverModel@crossinganimation': '_crossinganimation',
    '@DisplayMode@video_256': '_video_256',
    **{'@Playback@' + name[1:]: name for name in MCI_BSS
       if name not in ('_midi_open', '_midi_available', '_midi_playing', '_mci_playing')},
    '@MidiDevice@midi_open': '_midi_open',
    '@Playback@midi_available': '_midi_available',
    '@MidiDevice@midi_playing': '_midi_playing',
    '@PlaybackStatus@mci_playing': '_mci_playing',
}
MEMBER_NAMES = {public: member for member, public in MEMBER_PUBLICS.items()}


# The executable gives these routines C linkage. The recovered headers
# use C++ linkage. Require the full typed symbol on both sides of each
# object boundary and retain both spellings in the report.
EVENT_PUBLICS = {
    '@raftaccident$qv': '_raftaccident',
    '@initevents$qv': '_initevents',
    '@cleanupevents$qv': '_cleanupevents',
    '@SetEvent$qi': '_SetEvent',
    '@DaysEvents$qv': '_DaysEvents',
    '@ClearEvent$qi': '_ClearEvent',
    '@GenerateRandomEvents$quiui': '_GenerateRandomEvents',
    '@InitGameData$qv': '_InitGameData',
    '@CleanupGameData$qv': '_CleanupGameData',
}
EVENT_NAMES = {public: symbol for symbol, public in EVENT_PUBLICS.items()}


def storage_symbol(name):
    return name if name.startswith(('_', '@')) else '_' + name


def owned_storage(layout, definitions, public_types, local_records, types, sections,
                  data_fixups, literals, *, bc31=False):
    """Check named OMF ownership and collect each allowed fixup target."""
    expected = {}
    fields = {}
    statics = []
    for seg, (module, _, entries) in layout.items():
        offset = 0
        for name, typename, size, offsets in entries:
            if name.startswith(('_', '@')):
                member = MEMBER_NAMES.get(name, name)
                expected[seg, offset] = member
                check(definitions.get((seg, offset)) == member, 'Unexpected storage definitions')
                check(storage_type(types, public_types.get(member)) == (typename, size),
                      f'Unexpected public type {name}')
            else:
                statics.append((name, seg, offset, typename, size))
            for field in offsets:
                fields[seg, offset+field] = name
            offset += size
        # The profile pointer addresses the final literal in OREGON.OBJ.
        if seg == 2 and '@Main@iniFileName' in expected.values():
            target = offset + OREGON_DIALOG_BYTES
            check(len(data_fixups) == 1 and expected.get((2, data_fixups[0])) == '@Main@iniFileName'
                  and literals[data_fixups[0]:data_fixups[0]+4] == struct.pack('<HH', target, 0),
                  'Wrong iniFileName relocation')
            filename = literals[target:]
            check(len(filename) == len(INI_TEXT) and filename.endswith(b'\0')
                  and b'\0' not in filename[:-1], 'Invalid iniFileName literal')
        if seg == 2 and module in POOL_PREFIX:
            check(offset == POOL_PREFIX[module] < len(literals), f'Missing {module} literals')
            offset = len(literals)
        check(sections[seg-1][2] == offset, 'Wrong owned storage size')
    check(expected == definitions, 'Unexpected storage definitions')
    # Initialized and uninitialized storage occupy different segments.
    # The object debugger still records declarations in source order.
    # These orders come from the CD definition lines, e.g. lpWeather
    # at USERGAME.CPP:35 and dealdone at TRDMODEL.CPP:41.
    interleaved = {
        '@FilterChars$quiui': ('defaultStr', 'theText', 'theTitle', 'theStyle',
                                'theResult', 'theJustify'),
        '@SETUPTRADE$QSS': ('userwant', 'userqty', 'traderwant', 'traderqty',
                            'dealdone', 'ItemAndQty', 'exchangename'),
        '@CSimTime@NextDay$qv': ('monthdays', 'lpWeather', 'GameFormatVersion',
                                  'Company', 'GameName', 'hWeather'),
    }
    order = next((names for key, names in interleaved.items()
                  if layout is OWNED_SEGMENTS[key]), None)
    if layout is OWNED_SEGMENTS[STORE_PROC]:
        # STORE's function-local dlgProc has its own record.
        groups = [[s] for s in statics]
    elif order:
        by_name = {s[0]: s for s in statics}
        check(len(statics) == len(order) and set(by_name) == set(order),
              'Unexpected file statics')
        groups = [[by_name[name] for name in order]]
    else:
        groups = [statics]
    # BC3.1 lists locals last declaration first and uses a one-byte suffix.
    location = struct.Struct('<BBBHB' if bc31 else '<BBBHH')
    for group in groups:
        if bc31:
            group = group[::-1]
        if not group:
            continue
        first = group[0][0].encode('ascii')
        # WHOAMI.CPP lines 52-54 declare the static callback before the
        # two automatic variables. Both compilers list the three locals
        # in reverse order in the same record. Verify the stack entries
        # before reading the callback's data segment and offset.
        party = layout is OWNED_SEGMENTS[WHO_AM_I]
        prefix = b'\x06hFocus' if party else bytes([len(first)]) + first
        records = [r for r in local_records if r.startswith(prefix)]
        check(len(records) == 1, 'Invalid static definition _' + first.decode('ascii'))
        record, pos = records[0], 0
        if party:
            stack = struct.Struct('<BhB' if bc31 else '<BhH')
            for name, expected_type, displacement in (
                    (b'hFocus', ('uint16', 2), -8),
                    (b'dlgInfo', ('WhoAmIDlgInfo far *', 4), -6)):
                error = 'Invalid WHOAMI local ' + name.decode('ascii')
                check(record.startswith(bytes([len(name)]) + name, pos), error)
                index, pos = omf_index(record, pos + 1 + len(name))
                check(storage_type(types, index) == expected_type and
                      record[pos:pos+stack.size] == stack.pack(2, displacement, 0), error)
                pos += stack.size
        for name, seg, offset, typename, size in group:
            raw = name.encode('ascii')
            check(record[pos:pos+1+len(raw)] == bytes([len(raw)])+raw,
                  f'Invalid static definition _{name}')
            index, pos = omf_index(record, pos+1+len(raw))
            check(storage_type(types, index) == (typename, size) and
                  record[pos:pos+location.size] == location.pack(0, 1, seg, offset, 0),
                  f'Invalid static storage _{name}')
            pos += location.size
    return fields


# HUNTING.CPP uses a separate copy of trans in each of the first two functions.
# The other automatic arrays follow them in declaration order in DGROUP.
HUNT_ARRAYS = {
    '@Hunt@$bctr$qv': (0x156e, ('trans',)),
    '@Hunt@AnimalChance$qi': (0x1582, ('trans',)),
    '@Hunt@AddAnimal$qv': (0x1596, ('w', 'h', 'w2', 'h2', 'f', 't')),
    '@Hunt@MoveAnimal$qui': (0x160e, ('step', 'mf', 'agility', 'graze', 'ldf')),
    '@Hunt@CheckHit$qv': (0x1672, ('df', 'p', 'min_wieght', 'vary_weight')),
}


def omf_code(data, external=False, storage_bytes=None, *, bc31=None):
    """Reject unsupported record types, hidden gaps, aliases or extra code."""
    names = [None]
    segments = []
    code = bytearray()
    literals = bytearray()
    publics = {}
    read_storage = external or storage_bytes is not None
    definitions = {}
    public_types = {}
    types = {}
    pending = None
    local_records = []
    data_fixups = []
    init_offset = init_entry = None
    init_fixed = False
    group = None
    fixups = []
    externals = [None]
    landmark_body = None
    landmark_calls = []
    previous = None
    for kind, rec in omf_records(data):
        if bc31 and bc31.read(kind, rec, externals, publics):
            previous = None
            continue
        if kind == 0x96:  # LNAMES
            pos = 0
            while pos < len(rec):
                stop = pos + 1 + rec[pos]
                check(stop <= len(rec), 'Truncated segment name')
                names.append(rec[pos+1:stop].decode('ascii'))
                pos = stop
        elif kind == 0x98:  # SEGDEF, word-aligned public segment
            check(len(rec) == 6 and rec[0] == 0x48, 'Unsupported SEGDEF')
            segments.append((names[rec[3]], names[rec[4]], word(rec, 1)))
        elif kind == 0x9a:  # GRPDEF
            check(group is None and rec[1:] == bytes([255, 2, 255, 3]), 'Unexpected group')
            group = names[rec[0]]
        elif kind == 0xb0 and external and not bc31:
            # BC5 emits the inline USERGAME.H getter as the first communal
            # definition. It occupies external index 1 and code segment C001.
            symbol = LAST_LANDMARK.encode('ascii')
            check(len(externals) == 1 and segments and segments[0][0] == 'GRAVES_TEXT'
                  and rec == bytes([len(symbol)]) + symbol + bytes([0, 1, 49]),
                  'Invalid GetLastLandmark COMDEF')
            externals.append(LAST_LANDMARK)
            landmark_body = b''
        elif kind == 0x8c and external:  # EXTDEF
            check(len(rec) == rec[0] + 2 and rec[-1] == 0, 'Unsupported external')
            symbol = rec[1:-1].decode('ascii')
            check(bc31 or symbol != LAST_LANDMARK, 'Unexpected GetLastLandmark external')
            check(symbol not in MEMBER_NAMES and symbol not in EVENT_NAMES,
                  'Unexpected unscoped reference')
            externals.append(MEMBER_PUBLICS.get(symbol, EVENT_PUBLICS.get(symbol, symbol)))
        elif kind == 0x88 and read_storage and rec.startswith(b'\x00\xe6'):
            local_records.append(rec[2:])
        elif kind == 0x88 and read_storage and rec.startswith(b'\x00\xe3'):
            index, pos = omf_index(rec, 2)
            check(index not in types, 'Duplicate OMF storage type')
            types[index] = rec[pos:]
        elif kind == 0x88 and read_storage and rec.startswith(b'\x00\xe1') and pending:
            public_types[pending], _ = omf_index(rec, 2)
            pending = None
        elif kind == 0x90 and read_storage and rec[:2] in (bytes([1, 2]), bytes([1, 3])):
            check(len(rec) == 6 + rec[2] and rec[-1] == 0, 'Invalid storage public')
            offset = word(rec, len(rec)-3)
            key = rec[1], offset
            check(key not in definitions, 'Duplicate storage public')
            pending = definitions[key] = rec[3:-3].decode('ascii')
        elif kind == 0x90 or (kind == 0xb6 and external):  # PUBDEF or LPUBDEF
            pending = None
            check(rec[:2] == bytes([0, 1]) and len(rec) == 6 + rec[2] and rec[-1] == 0,
                  'Unsupported public symbol record')
            symbol = rec[3:-3].decode('ascii')
            check(symbol not in EVENT_NAMES, 'Wrong event linkage')
            if bc31:
                check(symbol != RIVER_SETUP_OMF, 'Expected short BC3.1 setup name')
                if kind == 0xb6:
                    check(symbol == '@_STCON_$qv', 'Unexpected BC3.1 local function')
                    symbol = MESSAGE_INIT
            else:
                check(symbol != RIVER_SETUP, 'Expected full BC5 setup name')
            name = RIVER_SETUP if symbol == RIVER_SETUP_OMF else EVENT_PUBLICS.get(symbol, symbol)
            offset = word(rec, len(rec)-3)
            check(name and offset not in publics and name not in publics.values(),
                  'Empty or duplicate OMF public')
            if kind == 0xb6:
                # BC3.1 lists the local startup routine before the public constructor.
                check((bc31 or publics.get(0) == MESSAGE_CTOR) and name == MESSAGE_INIT,
                      'Unexpected local startup routine')
                init_offset = offset
            publics[offset] = name
        elif kind == 0xa0 and read_storage and rec[0] == 2:
            check(len(rec) > 3 and word(rec, 1) == len(literals),
                  'Non-contiguous OMF data')
            data_base = len(literals)
            literals.extend(rec[3:])
            previous = 'data'
            continue
        elif kind == 0xa0 and external and rec[0] == 4:
            # _INIT_ contains the call type, priority and a 16:16 pointer.
            check(init_offset is not None and init_entry is None and
                  len(rec) == 9 and word(rec, 1) == 0, 'Invalid OMF startup record')
            init_entry = rec[3:]
            previous = 'init'
            continue
        elif kind == 0x9c and previous == 'init':
            # The pointer at +2 must be framed by and target segment 1 (CODE).
            check(rec == b'\xcc\x02\x54\x01', 'Invalid OMF startup fixup')
            init_fixed = True
        elif kind == 0xa0 and not bc31 and rec.startswith(b'\xc0'):
            check(landmark_body == b'' and rec[:4] == b'\xc0\x01\x00\x00' and len(rec) == 4+49,
                  'Invalid GetLastLandmark LEDATA')
            landmark_body = rec[4:]
            previous = None  # The getter has no fixups.
            continue
        elif kind == 0xa0:  # LEDATA may split a function over several records.
            check(rec[0] == 1 and word(rec, 1) == len(code), 'Non-contiguous OMF code')
            base = len(code)
            code.extend(rec[3:])
        elif kind == 0x9c and previous == 'data':
            # BC5 emits a single 16:16 pointer into DGROUP, targeting DATA.
            check(publics.get(0) == SIM_SPEED_PROC and
                  len(rec) == 5 and rec[0] & 0xfc == 0xcc and rec[2:] == b'\x14\x01\x02',
                  'Unexpected DATA relocation')
            data_fixups.append(data_base + ((rec[0] & 3) << 8) + rec[1])
            check(data_fixups[-1] + 4 <= len(literals), 'Invalid DATA relocation')
        elif kind == 0x9c and external:
            check(previous == 0xa0, 'FIXUPP without code')
            while rec:
                check(len(rec) >= 4, 'Truncated external fixup')
                site = base + ((rec[0] & 3) << 8) + rec[1]
                if not bc31 and rec[2:4] == b'\x54\xc0':
                    check(landmark_body is not None and rec[0] & 0xfc == 0xcc and
                          rec[4:5] == b'\x01' and site + 4 <= len(code),
                          'Invalid GetLastLandmark fixup')
                    landmark_calls.append(site)
                    fixups.append((site, 'far', LAST_LANDMARK))
                    rec = rec[5:]
                    continue
                if bc31 and rec[2:4] == b'\x54\xc0':
                    # A reference to a communal function or vtable, not a normal SEGDEF.
                    check(len(rec) >= 5, 'Truncated communal reference')
                    form, target = bc31.reference(rec[4], rec[0] & 0xfc)
                    check(site + (4 if form == 'far' else 2) <= len(code),
                          'Invalid communal fixup')
                    fixups.append((site, form, target))
                    rec = rec[5:]
                    continue
                if rec[0] & 0xfc == 0xc4 and rec[2:5] in (b'\x14\x01\x02', b'\x14\x01\x03'):
                    # Offset into this object's _DATA or _BSS, framed by DGROUP.
                    check(site + 2 <= len(code), 'Invalid DGROUP fixup')
                    fixups.append((site, 'segment', rec[4]))
                    rec = rec[5:]
                    continue
                if rec[0] & 0xfc == 0xc4 and rec[2:4] == bytes([0x54, 1]):
                    # A local OFFSET in CODE. The switch verifier below
                    # accounts for both dispatch operands and case targets.
                    check(site + 2 <= len(code), 'Invalid CODE offset')
                    fixups.append((site, 'code_offset', word(code, site)))
                    rec = rec[4:]
                    continue
                if rec[0] & 0xfc in (0xc8, 0xd4) and rec[2:4] == bytes([0x54, 1]):
                    # WinMain passes a callback defined in the same object.
                    # Require both words, with source and target in CODE.
                    check(site + 2 <= len(code), 'Invalid local callback site')
                    part = 'local_selector' if rec[0] & 0xfc == 0xc8 else 'local_offset'
                    fixups.append((site, part, word(code, site)))
                    rec = rec[4:]
                    continue
                if rec[0] & 0xfc == 0xcc and rec[2:4] == bytes([0x54, 1]):
                    # Far pointer framed by its own code segment. Its
                    # displacement must identify a public in this object.
                    check(site + 4 <= len(code) and word(code, site + 2) == 0,
                          'Invalid local far pointer')
                    fixups.append((site, 'local_far', word(code, site)))
                    rec = rec[4:]
                    continue
                if rec[0] & 0xfc == 0xcc and rec[2] == 0x56:
                    # Segment-relative far pointer framed by its target.
                    form, width, count = 'far', 4, 4
                elif rec[0] & 0xfc in (0xc8, 0xd4) and rec[2] == 0x56:
                    # BCC passes an external callback as a pair of word
                    # pushes. These use BASE and loader-resolved OFFSET.
                    form = 'callback_segment' if rec[0] & 0xfc == 0xc8 else 'callback_offset'
                    width, count = 2, 4
                else:
                    # Segment-relative offset framed by group 1 (DGROUP).
                    check(rec[0] & 0xfc == 0xc4 and rec[2:4] == bytes([0x16, 1]),
                          'Unexpected OMF external fixup')
                    form, width, count = 'data', 2, 5
                # External indices use two bytes starting at 128 in TRAVEL.
                index, end = omf_index(rec, count-1)
                check(0 < index < len(externals) and site + width <= len(code)
                      and (index >= 128 or end == count), 'Invalid external fixup')
                check(bc31 or externals[index] != LAST_LANDMARK, 'Unexpected GetLastLandmark external')
                if externals[index] in ('__AHSHIFT', '__AHINCR'):
                    # The SDK's __SegIncr takes the offset of _AHINCR in DGROUP.
                    # The compiler's huge-pointer addition uses a loader offset.
                    expected = 'data' if externals[index] == '__AHINCR' else 'callback_offset'
                    check(form == expected, 'Wrong OMF huge pointer relocation')
                    form = 'import_offset'
                fixups.append((site, form, externals[index]))
                rec = rec[end:]
        elif kind == 0x9c:  # FIXUPP
            # Accept just one segment-relative base fixup, framed by group 1
            # and targeting segment 2, without an additional displacement.
            check(previous == 0xa0 and len(rec) == 5 and rec[0] & 0xfc == 0xc8
                  and rec[2:] == bytes([0x14, 1, 2]), 'Unsupported OMF fixup')
            offset = base + ((rec[0] & 3) << 8) + rec[1]
            check(offset + 2 <= len(code) and word(code, offset) == 0, 'Bad base fixup')
            fixups.append(offset)
        elif kind not in (0x80, 0x88, 0x94, 0x8a):  # THEADR, COMENT, LINNUM, MODEND
            raise ValueError(f'Unsupported OMF record {kind:#x}')
        previous = kind

    if not bc31 and publics.get(0) == ABOUT_PROC:
        # In the old constructor ABI BC5 emits STDLIB.H's random(int) at
        # the end of ABOUT_TEXT. Its file-local symbol precedes the BSS
        # definitions in a Turbo Debugger record, with no separate PUBDEF.
        prefix = bytes([len(ABOUT_RANDOM)]) + ABOUT_RANDOM.encode('ascii')
        records = [i for i, rec in enumerate(local_records) if rec.startswith(prefix)]
        check(len(records) == 1 and publics == {0: ABOUT_PROC}, 'Missing local random function')
        rec = local_records[records[0]]
        index, pos = omf_index(rec, len(prefix))
        check(types.get(index) == b'\x00\x00\x00\x23\x04\x04\x00' and
              rec[pos:pos+3] == b'\x18\x00\x01' and rec[pos+5:pos+7] == bytes(2),
              'Invalid local random type')
        offset = word(rec, pos+3)
        check(offset == 2463 and len(code) == offset+43, 'Invalid local random extent')
        publics[offset] = ABOUT_RANDOM
        local_records[records[0]] = rec[pos+7:]
    if bc31:
        check((init_offset is not None) == (publics.get(0) == MESSAGE_CTOR),
              'Invalid BC3.1 startup owner')
    if publics.get(0) == MESSAGE_CTOR:
        check(init_fixed and len(segments) == 4 and
              segments[-1] == ('_INIT_', 'INITDATA', 6), 'Missing startup segment')
        check(init_entry[0] == 1 and word(init_entry, 2) == init_offset and
              word(init_entry, 4) == 0, 'Invalid startup routine pointer')
        if storage_bytes is not None:
            storage_bytes[4] = init_entry
        segments.pop()
    layout = OWNED_SEGMENTS.get(publics.get(0))
    pool_start = 0
    if layout:
        check(read_storage and len(segments) == 3, 'Missing owned storage segments')
        fields = owned_storage(layout, definitions, public_types, local_records, types, segments,
                               data_fixups, literals, bc31=bool(bc31))
        if publics[0] == TITLE_PROC:
            check(literals[:POOL_PREFIX['TITLE']] == b'\x01\x00', 'Invalid showTitle initializer')
        if publics[0] == '@CloseMidi$qv':
            check(literals[:POOL_PREFIX['MCIWRAP']] == bytes(2),
                  'Invalid no_sound initializer')
        if 2 in layout:
            pool_start = POOL_PREFIX.get(layout[2][0], len(literals))
        elif publics[0] == MESSAGE_CTOR:
            check(literals == b'     %d %s\n\0     %s %s\n\0', 'Wrong supply list formats')
        elif literals:
            check(publics[0] in (EVENT_PROC, WHO_AM_I, INTRO_PROC, ABOUT_PROC, '@IsAtLandmark$qv',
                                 GUIDE_PROC, '@CRandomEvent@DoDelay$qs', '@SETUPRIVERCROSSING$QUIS',
                                 '@MainWindow@LoadFrame$qv'),
                  'Unexpected initialized storage')
        bss_size = sum(row[2] for row in layout[3][2]) if 3 in layout else 0
        if storage_bytes is not None:
            storage_bytes.update({2: bytes(literals), 3: bytes(bss_size)})
    else:
        check(not definitions and (external or not literals), 'Unexpected storage definitions')
        bss_size = 0
    check(len(segments) == 3 and segments[0][1:] == ('CODE', len(code))
          and segments[1:] == [('_DATA', 'DATA', len(literals)), ('_BSS', 'BSS', bss_size)]
          and group == 'DGROUP', 'Unexpected OMF segments')
    offsets = sorted(publics)
    check(offsets and offsets[0] == 0 and offsets[-1] < len(code), 'Unowned code')
    functions = {publics[a]: bytes(code[a:b])
                 for a,b in zip(offsets, offsets[1:] + [len(code)])}
    if not bc31 and (landmark_body is not None or publics[0] == '@CGrave@$bctr$qv'):
        # The two far calls in SaveGrave and GraveToday have zero addends.
        # resolve_function validates them before applying TLINK's relaxation.
        check(publics[0] == '@CGrave@$bctr$qv' and landmark_body and LAST_LANDMARK not in functions
              and sorted(landmark_calls) == [0x209, 0x3af], 'Incomplete GetLastLandmark definition')
        functions[LAST_LANDMARK] = landmark_body
    if external:
        referenced = set()
        for i, (site, form, target) in enumerate(fixups):
            if form != 'segment':
                continue
            offset = word(code, site)
            if target == 2 and offset >= pool_start:
                fixups[i] = (site, 'literal', offset)
                continue
            key = target, offset
            check(layout and key in fields, 'Unexpected DGROUP target in owned storage')
            referenced.add(key)
            name = storage_symbol(fields[key])
            if name == '_DefEditWndProc' and offset == 2:
                # The constructor saves DX:AX. The subclass passes the same
                # selector and offset back to CallWindowProc.
                save = code[site-2:site] == b'\x89\x16' and code[site+2:site+3] == b'\xa3'
                push = code[site-2:site] == code[site+2:site+4] == b'\xff\x36'
                second = site + (3 if save else 4)
                check((save or push) and second+2 <= len(code) and word(code, second) == 0,
                      'Invalid edit procedure pointer pair')
            fixups[i] = (site, 'owned', name)
        if layout:
            names_in_unit = {storage_symbol(name) for _, _, group in layout.values()
                             for name, _, _, _ in group}
            # Only USERGAME reads the event bounds. The object that defines
            # them has no references to its own data.
            expected_fields = set() if publics[0] == '_raftaccident' else fields.keys()
            check(referenced == expected_fields and not set(externals).intersection(names_in_unit),
                  'Missing or conflicting DGROUP definition')
        # The INI filename has its own data fixup and is checked against
        # the original loader record by verify_owned_segments.
        end = pool_start + OREGON_DIALOG_BYTES if publics[0] == SIM_SPEED_PROC else len(literals)
        block = bytes(literals[pool_start:end])
        if block:
            check(block.endswith(b'\0'), 'Unterminated literal data')
            starts = {0} | {i+1 for i, b in enumerate(block[:-1]) if not b}
            if '@DROPDLGPROC$QUIUSUSL' in functions:
                # Two position keys, five repeated weight suffix pairs,
                # the Food label, two diagnostics, three error fragments,
                # and the choice warning with its empty caption.
                drop = block[DROP_STRING_OFFSET:DROP_STRING_OFFSET+234]
                check(len(block) == 912 and drop.count(b'\0') == 20,
                      'Invalid Drop dialog strings')
            if GUIDE_PROC in functions:
                # Two automatic arrays hold the base name and suffix for the narration.
                check(block.startswith(b'gb' + bytes(19) + b'.wav\0'), 'Invalid Guide Book audio name')
                starts.difference_update(range(1, 21))
            if '@CUserGame@GetVictim$qv' in functions:
                # The first ten bytes are one automatic short array.
                check(block[:10] == bytes(10), 'Invalid alive initializer')
                starts.difference_update(range(1, 10))
            if '@Rafting@$bctr$qv' in functions:
                # Four five-word sprite tables, a sixty-word route and
                # two twelve-long rock paths precede the eight strings.
                check(len(block) == 404 and block[256:].count(b'\0') == 8,
                      'Invalid rafting data size')
                starts = {0, 10, 20, 30, 40, 160, 208} | {i for i in starts if i >= 256}
            if '@Hunt@$bctr$qv' in functions:
                # The two translation arrays and 15 frame tables precede
                # the dialog strings, in the CD's declaration order.
                check(len(block) == 380, 'Invalid animal array size')
                trans = struct.pack('<10h', 2, 3, 10, 0, 1, 6, 4, 5, 7, 9)
                check(block[:40] == trans * 2, 'Invalid animal frequency indices')
                check(digest(block[340:]) ==
                      'c0678eb782c1d258697e40dd42a97727a631d21971d246a5cec91ac420699eb0',
                      'Invalid hunting dialog literals')
                starts = set(range(0, 340, 20)) | {340, 368}
            if '@LoadGame$qui' in functions:
                # The three file dialogs copy double-null-terminated filters
                # to automatic arrays before calling the common dialogs.
                check(digest(block[:80]) ==
                      '6fc2401e68dff9ab482ecfd5611312f9106cd0f43cc1b7e72f591142d2ee7563',
                      'Invalid file dialog filters')
                starts = {0, 27, 54} | {i for i in starts if i >= 80}
            if '@SETUPTRADE$QSS' in functions:
                # Two automatic word arrays precede the two distinct format strings.
                check(block == struct.pack('<17H', *([1]*8), 16181, 16182, 16184, 16185, 16191,
                                           16193, 16195, 16201, 16194) + b'%d %s\0%d %s\0',
                      'Invalid trade initializers')
                starts = {0, 16, 34, 40}
            refs = {t for _, form, t in fixups if form == 'literal'}
            check({pool_start + i for i in starts} == refs, 'Unreferenced literal or invalid string offset')
        local_words = {(site, kind) for site, kind, _ in fixups
                       if kind in ('local_selector', 'local_offset')}
        for i, (site, form, target) in enumerate(fixups):
            if form == 'literal':
                check(block, 'Missing literal data')
                fixups[i] = (site, form, block)
            if form in ('local_selector', 'local_offset'):
                selector = form == 'local_selector'
                pair = site if selector else site-3
                check((pair, 'local_selector') in local_words and
                      (pair+3, 'local_offset') in local_words,
                      'Missing local callback word')
                address = word(code, pair+3)
                callback = publics.get(address)
                if publics[0] == TRADE_DUDE:
                    check(callback == TRADE_DUDE and word(code, pair) == 0,
                          'Invalid trade callback')
                elif publics[0] == GUIDE_PROC:
                    check(callback == GUIDE_INDEX_PROC and word(code, pair) == 0,
                          'Invalid Guide Book index callback')
                elif publics[0] == DEATH_PROC:
                    check(callback == EPITAPH_PROC and word(code, pair) == 0,
                          'Invalid epitaph callback')
                elif publics[0] == '@FilterChars$quiui':
                    check(callback == '@OTMSGBOXPROC$QUIUSUSL' and word(code, pair) == 0,
                          'Invalid message box callback')
                elif publics[0] == STORE_PROC:
                    check(callback == STORE_EXPLAIN and word(code, pair) == 0,
                          'Invalid store callback')
                elif publics[0] == WHO_AM_I:
                    check(callback == WHO_AM_I_EXPLAIN and word(code, pair) == 0,
                          'Invalid occupation dialog callback')
                elif publics[0] == '@NewGlobalLogBuf$qv':
                    check(callback == '@LOGWNDPROC$QUIUIUIL' and word(code, pair) == 0,
                          'Invalid edit callback')
                else:
                    check(publics[0] == '@WNDPROC$QUIUIUIL' and callback == '@FIND_PREV_WND$QUIL'
                          and word(code, pair) == 0, 'Invalid previous-instance callback')
                fixups[i] = (site, 'callback_segment' if selector else 'callback_offset', callback)
            if form == 'local_far':
                check(target in publics, 'Unknown local far call destination')
                fixups[i] = (site, form, publics[target])
    return functions, fixups


def compare(name, original, candidate):
    mismatch = next((i for i,(x,y) in enumerate(zip(original, candidate)) if x != y), None)
    if mismatch is None and len(original) != len(candidate):
        mismatch = min(len(original), len(candidate))
    return dict(name=name, original_size=len(original), candidate_size=len(candidate),
                original_sha256=digest(original), candidate_sha256=digest(candidate),
                first_difference=mismatch, exact=mismatch is None)


def compare_libmain(dll, obj):
    """Resolve the one OMF DGROUP reference to the NE selector-chain sentinel.

    The startup segment's internal far pointer identifies the application
    callback in segment 2. There are no symbols in this DLL. Require the
    entire second segment and verify the independent NE relocation record.
    """
    functions, fixups = omf_code(obj)
    check(list(functions) == ['LIBMAIN'] and len(fixups) == 1, 'Expected LibMain only')
    ne = struct.unpack_from('<I', dll, 0x3c)[0]
    check(dll[:2] == b'MZ' and dll[ne:ne+2] == b'NE' and word(dll, ne+0x1c) == 3,
          'Expected a three-segment NE DLL')
    table = ne + word(dll, ne+0x22)
    shift = word(dll, ne+0x32)
    dgroup = word(dll, ne+0x0e)
    check(dgroup == 3 and word(dll, table+20) & 1, 'Expected segment 3 as DLL DGROUP')

    def segment(index):
        sector, size, flags, _ = struct.unpack_from('<4H', dll, table + 8*(index-1))
        start = sector << shift
        check(size and not flags & 1 and flags & 0x100, 'Expected relocated code')
        end = start+size
        records = [struct.unpack_from('<BBHHH', dll, end+2+8*i)
                   for i in range(word(dll, end))]
        return dll[start:end], records

    startup, calls = segment(1)
    code, selectors = segment(2)
    check(any((kind, target, seg, dest) == (3, 0, 2, 0)
              and 0 < site <= len(startup)-4 and startup[site-1] == 0x9a
              for kind,target,site,seg,dest in calls), 'Startup does not call LibMain')
    offset = fixups[0]
    # The last word of an internal selector-only fixup does not name a
    # destination offset. This test makes no claim about linker table bytes.
    check(len(selectors) == 1 and selectors[0][:4] == (2, 0, offset, dgroup)
          and word(code, offset) == 0xffff, 'DLL selector and OMF fixup disagree')
    candidate = functions['LIBMAIN']
    projected = bytearray(candidate)
    struct.pack_into('<H', projected, offset, 0xffff)
    return dict(raw=compare('LIBMAIN', code, candidate), selector_offset=offset,
                ne_code=compare('LIBMAIN', code, projected),
                startup_size=len(startup), startup_compared=False)


# BCC resolves calls within one object with PUSH CS / CALL rel16.
# These have no OMF fixup. Validate each compiled displacement against
# the named definition in the candidate object before projecting it.
DIRECT_CALLS = {
    '@MainWindow@$bctr$qv': ('@MainWindow@LoadSplash$qv', '@MainWindow@LoadFrame$qv'),
    ABOUT_PROC: (ABOUT_RANDOM, ABOUT_RANDOM),
    '@Hunt@AddAnimal$qv': ('@Hunt@AnimalChance$qi',),
    '@Hunt@CheckAnimalBounds$qi': ('@Hunt@RemoveObject$qi',),
    '@Hunt@MoveAnimal$qui': (
        '@Hunt@CheckAnimalBounds$qi', '@Hunt@CheckWater$qi', '@Hunt@RemoveObject$qi',
        '@Hunt@CheckAnimalBounds$qi', '@Hunt@CheckAnimalBounds$qi'),
    '@Hunt@MoveBullet$qui': (
        '@Hunt@EraseBullet$quii', '@Hunt@RemoveObject$qi', '@Hunt@EraseBullet$quii',
        '@Hunt@RefreshObjects$quii'),
    '@Hunt@FireGun$qv': ('@Hunt@InsertObject$qi',),
    '@Hunt@HuntMessageLoop$qui': (
        '@Hunt@AddAnimal$qv', '@Hunt@MoveBullet$qui', '@Hunt@MoveAnimal$qui',
        '@Hunt@MoveBullet$qui'),
    '@HUNTDLGPROC$QUIUIUIL': (
        '@Hunt@$bdtr$qv', '@Hunt@FireGun$qv', '@Hunt@RefreshObjects$quii',
        '@Hunt@HuntMessageLoop$qui'),
    '@InitHuntDlg$qui': ('@Hunt@$bctr$qv',),
    '@OTMSGBOXPROC$QUIUSUSL': ('@MapDlgControl$quiiii',) * 3,
    '@OpenMCI$quinzc': ('@CloseMCI$qv', '@CloseMCI$qv'),
    '@GetDropChoice$quin8DropInfo': ('@DropErrorMessage$quiui',) * 6,
    TITLE_PAINT: (TITLE_LEGENDS,),
    '@InitLegendDlg$qui': ('@LegendList@$bctr$qv', '@LegendList@Load$qv'),
    '@LEGENDDLGPROC$QUIUSUSL': (
        '@InitLegendDlg$qui', '@DrawLegendItem$quin17tagDRAWITEMSTRUCT',
        '@LegendList@Save$qv', '@LegendList@Restore$qv', '@LegendList@Delete$qi'),
    '@InitStoreDlg$quii': ('@FillStoreFields$quii',),
    '@CGrave@GraveToday$qv': ('@CGrave@GraveSetting$qv',),
    '@SaveGame$qui': ('@GetLogSize$qv', '@checkdiskspace$quil'),
    '@ExportLog$qui': ('@GetLogSize$qv', '@checkdiskspace$quil'),
    TRAVEL_CROSSING: (
        '@TravelClass@DisplayOxBoxCondition$qui',),
    TRAVEL_DLG: (
        '@TravelClass@Cleanup$qv', '@TravelClass@CycleColors$qv', '@TravelClass@Update$qui',
        '@TravelClass@Animate$qui', '@TravelClass@Stop$qui', '@TravelClass@Suspend$qui',
        '@TravelClass@UpdateConditions$qui', '@TravelClass@DisplayOxBoxCondition$qui',
        '@TravelClass@Continue$qui', '@TravelClass@Stop$qui', '@TravelClass@SetTunes$qui',
        '@TravelClass@Resume$qui', '@TravelClass@Resume$qui',),
    TRAVEL_COMMAND: (
        '@TravelClass@Suspend$qui', '@TravelClass@DoDrop$qui', '@TravelClass@Continue$qui',
        '@TravelClass@DoGuideBook$quii', '@TravelClass@Continue$qui', '@TravelClass@Stop$qui',
        '@TravelClass@DoStatus$qui', '@TravelClass@DoRations$qui', '@TravelClass@Continue$qui',
        '@TravelClass@DoTrade$qui', '@TravelClass@Continue$qui', '@TravelClass@DoTalk$qui',
        '@TravelClass@Continue$qui', '@TravelClass@DoRest$qui', '@TravelClass@Continue$qui',
        '@TravelClass@DoPace$qui', '@TravelClass@Continue$qui', '@TravelClass@Continue$qui',
        '@TravelClass@Stop$qui', '@TravelClass@Continue$qui', '@TravelClass@Stop$qui',
        '@TravelClass@Stop$qui',),
    '@MainWindow@ToggleMusic$qv': ('@MainWindow@ToggleItem$qii',),
    '@MainWindow@ToggleSound$qv': ('@MainWindow@ToggleItem$qii',),
    '_InitGameData': ('@CUserGame@$bctr$qv', '@CUserGame@NewGame$qv'),
    '@CUserGame@UpdateFood$qv': ('@CUserGame@PeopleCount$qv',),
    '@CUserGame@UpdateMiles$qi': ('@CUserGame@GetWagonWeight$qv',),
    '@CUserGame@UpdatePartyHealth$qv': ('@CUserGame@PeopleCount$qv',) * 3,
    '@CUserGame@ANewDay$qi': (
        '@CSimTime@NextDay$qv', '@CUserGame@UpdateMiles$qi', '@CUserGame@UpdateWeather$qv',
        '@CUserGame@UpdateFood$qv', '@CUserGame@UpdatePartyHealth$qv'),
    '@MainWindow@CleanupChildren$qv': ('@MainWindow@CheckLogSave$qv',),
    '@DoFord$qv': ('@LoseSupplies$qsn11CSupplyList', '@LoseOxen$qsn11CSupplyList',
                   '@LosePeople$qsn11CSupplyList', '@LoseSupplies$qsn11CSupplyList'),
    '@DoCaulk$qv': ('@LosePeople$qsn11CSupplyList', '@LoseSupplies$qsn11CSupplyList'),
    '@DORIVERCROSSING$QUI': ('@DoFord$qv', '@DoCaulk$qv', '@DoFerry$qv'),
    '@DoFerry$qv': ('@LosePeople$qsn11CSupplyList', '@LoseOxen$qsn11CSupplyList',
                    '@LoseSupplies$qsn11CSupplyList'),
    MESSAGE_INIT: (MESSAGE_CTOR,),
    FILL_MESSAGE: ('@CUserMessage@UpdatePronouns$qs',),
    '@RaisedPanel@$bctr$quiui': ('@RaisedPanel@LoadRes$quiui',),
    '@DIBObj@LoadRes$quiui': ('@DIBObj@LoadDIB$quiuiiiii',),
    '@CSimTime@InitMonth$qs': ('@CSimTime@FormatDate$qv',),
    '@CUserGame@InitMonth$qs': ('@CSimTime@InitMonth$qs',) * 2,
    '@CUserGame@GetWagonWeightStr$qv': ('@CUserGame@GetWagonWeight$qv',),
    '@RiverCrossClass@ShowWagon$quiul': ('@RiverCrossClass@RefreshObject$quii',) * 6,
    '@Rafting@MoveRocks$qui': ('@Rafting@RefreshObjects$quii',),
    '@Rafting@CheckHit$qui': ('@Rafting@RefreshObjects$quii',),
    '@Rafting@RaftMessageLoop$qui': (
        '@Rafting@MoveRaft$quii', '@Rafting@MoveCliffs$qui',
        '@Rafting@MoveLittleRaft$qui', '@Rafting@AddRock$qv',
        '@Rafting@MoveRocks$qui',
    ),
    RAFT_PROC: (
        '@Rafting@$bdtr$qv', '@Rafting@RefreshObjects$quii',
        '@Rafting@RaftMessageLoop$qui',
    ),
    '@InitRaftDlg$qui': ('@Rafting@$bctr$qv',),
    '@Rafting@MoveRaft$quii': ('@Rafting@RefreshObjects$quii',),
    '@MapClass@Update$quii': ('@MapClass@DrawPathPoint$quiii',),
    '@TrottyOxClass@DisplayOx$quiululiii': (
        '@TrottyOxClass@DisplayLandmark$quiuli', '@TrottyOxClass@DisplayLandmark$quiuli',
        '@TrottyOxClass@AnimateOx$quiul', '@TrottyOxClass@DisplayLandmark$quiuli'),
    '@RiverCrossClass@Display$quiul': ('@RiverCrossClass@Animate$quiul',),
    '@RiverCrossClass@MoveWagon$qul': tuple(
        f'@RiverCrossClass@Move{step}$qul' for step in (
            'Debris', 'FordOK', 'FordSink', 'FloatOK', 'FloatTip', 'FerryOK', 'FerryBreak')),
    '@TravelClass@DoPace$qui': ('@TravelClass@ChangePace$quiii',),
    '@TravelClass@DoRations$qui': ('@TravelClass@ChangeRations$quiii',),
    '@TravelClass@SetButtons$quii': ('@TravelClass@EnableButton$quiii',) * 27,
    '@TravelClass@HandleRiverCrossingResults$qui': ('@TravelClass@EstimateDistance$qnit1',),
    '@TravelClass@Stop$qui': ('@TravelClass@SetButtons$quii',),
    '@TravelClass@UpdateConditions$qui': ('@TravelClass@DisplayTherm$qui',
                                         '@TravelClass@DisplayWeather$qui'),
    '@TravelClass@UpdateHalfDay$qui': ('@TravelClass@UpdateConditions$qui',),
    '@TravelClass@UpdateHalfNight$qui': ('@TravelClass@DisplayOxBoxCondition$qui',
                                        '@TravelClass@UpdateConditions$qui'),
    '@TravelClass@UpdateWaitDay$qui': ('@TravelClass@DisplayOxBoxCondition$qui',
                                      '@TravelClass@Stop$qui', '@TravelClass@UpdateConditions$qui'),
    '@TravelClass@Continue$qui': ('@TravelClass@CheckContinue$qui',),
    '@TravelClass@DoRest$qui': ('@TravelClass@Continue$qui',),
    '@TravelClass@Update$qui': ('@TravelClass@EstimateDistance$qnit1',
                               '@TravelClass@CheckLocation$quini',
                               '@TravelClass@ArrivedAtLandmark$qui',
                               '@TravelClass@OnTheTrail$qv', '@TravelClass@OnTheTrail$qv'),
    '@TravelClass@UpdateRiverCrossing$qui': ('@TravelClass@Stop$qui',
                                            '@TravelClass@HandleRiverCrossingResults$qui'),
    '@TravelClass@WaitAtRiver$qui': ('@TravelClass@CycleColors$qv',),
    '@DrawBtn$quin17tagDRAWITEMSTRUCTui': (
        '@TravelClass@DrawBtnDim$quiui', '@TravelClass@DrawBtnUp$quiui',
        '@TravelClass@DrawBtnDown$quiui', '@TravelClass@DrawBtnDim$quiui',
        '@TravelClass@DrawBtnUp$quiui'),
    '@InitTravelDlg$qui': (TRAVEL_INIT,),
    '@PaintTravelDlg$qui': ('@TravelClass@Display$quiui',),
    '@FixWagonPart$qn12CRandomEventss': ('@CRandomEvent@CopyDefaults$qv',
                                        '@CRandomEvent@DoDelay$qs'),
    '@CBrokenAxle@DoEvent$qv': ('@FixWagonPart$qn12CRandomEventss',),
    '@CBrokenTongue@DoEvent$qv': ('@FixWagonPart$qn12CRandomEventss',),
    '@CBrokenWheel@DoEvent$qv': ('@FixWagonPart$qn12CRandomEventss',),
    '_DaysEvents': ('_SetEvent',) * 14 + ('@BreakAPart$qv',) * 2 + ('_SetEvent',) * 5,
    '@BreakAPart$qv': ('_SetEvent',),
}
for cls, _, delays in EVENT_HANDLERS:
    calls = ('@CRandomEvent@CopyDefaults$qv',)
    DIRECT_CALLS[f'@{cls}@DoEvent$qv'] = calls + (('@CRandomEvent@DoDelay$qs',) if delays else ())


# Entire mismatched functions are excluded from match totals. Permit only
# these diagnostics, never project or mask the differing instruction.
# OREGON uses SHL AX,1 to double a scene index and a supply count.
# BCC 5 emits ADD AX,AX. Both methods have callers in the same object.
WORK_IN_PROGRESS = {
    # BC5 uses LEA AX,[DI+1] instead of MOV AX,DI and INC AX.
    '@Hunt@RemoveObject$qi': (158, ((47, '8bc740', '8d4501'),)),
    # The original success path shares the previous jump to the epilogue.
    '@checkdiskspace$quil': (130, ((122, 'f9', '00'),)),
    # LANDMARK.H and USERGAME.H inline methods in STORE, TRVDLG and HUNTING.
    '@CLandmark@GetTalkerBmpID$qs': (31, ((13, 'd1e0', '03c0'),)),
    '@CLandmark@GetSceneID$qv': (131, ((112, 'd1e0', '03c0'),)),
    '@CUserGame@SetHealthCondition$qss': (32, ((13, 'd1e0', '03c0'),)),
    '@CUserGame@GetHealthWord$qs': (74, ((16, 'd1e0', '03c0'), (33, 'd1e0', '03c0'),
                                         (68, 'eb', '00'))),
    # BC5 adds the index to itself where the CD uses SHL AX,1.
    '@GETTRADERBMP$QV': (59, ((38, 'd1e0', '03c0'),)),
    '@DOTRADE$QV': (165, ((52, 'd1e0', '03c0'), (82, 'd1e0', '03c0'))),
    # BC5 jumps directly to each epilogue instead of sharing an earlier return.
    '@NewGlobalLogBuf$qv': (122, ((115, 'ce', '00'),)),
    '@LogClass@ReadLog$qnzc': (43, ((38, 'f7', '00'),)),
    '@WNDPROC$QUIUIUIL': (140, ((124, 'ec', '04'),)),
    '@FIND_PREV_WND$QUIL': (57, ((49, 'f9', '00'),)),
    '@DORIVERCROSSING$QUI': (139, (
        (38, '0f', '0d'), (43, '10', '0e'),
        (50, '8bf0eb0e0ee825feebf60ee805ff', 'eb0a0ee827feeb040ee807ff8bf0'),
        (65, 'f0', '02'))),
    # BC5 doubles BX and AX by addition in the switch and depth calculation.
    '@DoFord$qv': (401, ((90, 'd1e3', '03db'),)),
    '@DoCaulk$qv': (230, ((120, 'd1e0', '03c0'),)),
    '@CWellAgain@DoEvent$qv': (130, ((30, 'd1e0', '03c0'), (92, 'd1e0', '03c0'))),
    '@SETWELLEVENT$QS': (55, ((35, 'd1e0', '03c0'),)),
    '@SETDROWNINGEVENT$QS': (55, ((35, 'd1e0', '03c0'),)),
    '@CUserGame@GetHealthCounter$qs': (31, ((13, 'd1e0', '03c0'),)),
    '@CUserGame@SetHealthCounter$qss': (32, ((13, 'd1e0', '03c0'),)),
    '@CUserGame@GetHealthCondition$qs': (31, ((13, 'd1e0', '03c0'),)),
    '@CUserMessage@GetFinishedMessage$qs': (44, ((39, 'f1', '00'),)),
    '@CUserGame@GetVictim$qv': (118, ((61, 'd1e3', '03db'), (95, 'd1e0', '03c0'),
                                    (108, 'e7', '00'))),
    '@CLandmark@GetNextLandmark$qs': (40, ((35, 'f3', '00'),)),
    '@CLandmark@GetDistance$qs': (40, ((35, 'f3', '00'),)),
    '@CSimTime@NextDay$qv': (123, ((28, 'd1e3', '03db'),)),
    '@CUserGame@GameOK$qv': (129, ((121, 'f9', '00'),)),
    '@CUserGame@UpdateFood$qv': (157, ((76, '8bc648', '8d44ff'),)),
    '@CUserGame@UpdateMiles$qi': (545, ((161, 'd1e0', '03c0'), (178, 'd1e0', '03c0'))),
    '@CUserGame@UpdatePartyHealth$qv': (597, (
        (38, 'd1e0', '03c0'), (55, 'd1e0', '03c0'), (75, 'd1e0', '03c0'),
        (91, 'd1e0', '03c0'), (113, 'd1e0', '03c0'), (171, 'd1e0', '03c0'),
        (305, 'd1e2', '03d2'), (361, 'd1e0', '03c0'))),
    '@CUserGame@NewGame$qv': (379, ((229, 'd1e0', '03c0'), (245, 'd1e2', '03d2'),
                                    (269, 'd1e0', '03c0'))),
    '@CSupplyList@$bctr$qv': (73, ((42, 'd1e0', '03c0'),)),
    '@CSupplyList@SomethingThere$qv': (48, ((18, 'd1e0', '03c0'),)),
    # Both lookups in visited[] double the index in BX.
    '@MapClass@SetPath$qv': (305, ((83, 'd1e3', '03db'), (105, 'd1e3', '03db'))),
    '@CUserGame@GetWagonWeight$qv': (107, ((36, 'd1e0', '03c0'),)),
    # BC5 shares the SetEvent call at the last case. The CD shares it at the first.
    '@BreakAPart$qv': (65, (
        (35, '10', '0b'), (40, '0f', '0a'),
        (45, '0ee8fbfe59eb086a12ebf56a13', 'eb066a12eb026a130ee8f3fe59'),
        (59, 'f1', '00'))),
    '@CRandomEvent@$bctr$qv': (126, ((50, 'd1e0', '03c0'),)),
    '@CDeath@DoEvent$qv': (458, ((25, 'd1e0', '03c0'), (98, 'd1e3', '03db'))),
    '@CIndianHelp@DoEvent$qv': (231, ((107, 'd1e3', '03db'), (146, 'd1e0', '03c0'))),
    '@CRandomEvent@CopyDefaults$qv': (193, ((99, 'd1e0', '03c0'),)),
    # Delete increments a copied index where BC5 takes the address with LEA.
    # Restore's last JMP goes to the first JMP instead of the epilogue.
    '@LegendList@Delete$qi': (132, ((31, '8bc640', '8d4401'),)),
    '@LegendList@Restore$qv': (132, ((123, 'be', '00'),)),
    # GraveSetting has the same return jump difference as Restore.
    # GetLastLandmark doubles the index with SHL in the original and ADD in BC5.
    '@CGrave@GraveSetting$qv': (169, ((161, 'f9', '00'),)),
    LAST_LANDMARK: (49, ((30, 'd1e0', '03c0'),)),
    # The original success path jumps via the earlier return at +202.
    # BC5 jumps straight to the same epilogue at +241.
    '@CHECKGAMESAVEDLGPROC$QUIUSUSL': (252, ((236, 'dd', '04'),)),
    # BC5 uses different jump targets on the return paths. The window
    # dimensions have the same two doubling differences as the supply list.
    '@MainWindow@CheckScore$qv': (35, ((30, 'f8', '00'),)),
    '@MainWindow@CreateMainWindow$qv': (202, ((47, 'd1e0', '03c0'), (80, 'd1e0', '03c0'))),
}


# Only the loader lookup uses the original sites after a change in instruction length.
# Check complete bodies on both sides, including every branch and relative call.
# The two three-choice dialogs have identical changes in BC5. Their
# original and linked hashes still identify distinct resources and buttons.
CHANGE_LOADER_SITES = {
    68: 67, 74: 73, 79: 78, 87: 86, 111: 110, 117: 116,
    131: 130, 145: 144, 158: 157, 169: 168, 179: 178, 195: 194,
    207: 206, 218: 217, 231: 230, 255: 254, 290: 289, 304: 303,
    315: 314, 337: 336, 365: 364, 376: 375, 560: 566, 576: 582,
    583: 589, 599: 605, 624: 630, 649: 655, 674: 680, 699: 705,
    724: 730, 749: 755, 774: 780, 799: 805, 825: 831, 838: 844,
    855: 870, 869: 884, 898: 914, 918: 934, 938: 954, 958: 974,
    978: 994, 998: 1014, 1018: 1034, 1038: 1054, 1052: 1068, 1086: 1126,
    1098: 1138, 1116: 1157, 1122: 1163, 1135: 1176, 1154: 1195, 1175: 1091,
    1181: 1097, 1192: 1233, 1209: 1250, 1218: 1259, 1226: 1267, 1237: 1278,
    1256: 1216, 1262: 1222, 1280: 1293, 1286: 1299, 1294: 1307, 1303: 1316,
    1313: 1326, 1354: 1367, 1376: 1389, 1400: 1422, 1412: 1434, 1543: 1508,
    1672: 1638, 1790: 1756, 1808: 1830, 1900: 1892}

CHANGE_INSTRUCTIONS = (
    (30, 3, 3), (46, 3, 3), (61, 5, 6), (388, 8, 7), (537, 14, 8), (837, 3, 3),
    (848, 9, 0), (896, 5, 4), (1077, 27, 3), (1113, 9, 9), (1132, 2, 2), (1142, 7, 6),
    (1199, 3, 2), (1210, 5, 6), (1282, 3, 31), (1374, 3, 3), (1393, 9, 0), (1455, 6, 6),
    (1464, 3, 3), (1503, 14, 2), (1534, 2, 2), (1553, 2, 2), (1572, 14, 25), (1594, 3, 3),
    (1633, 14, 2), (1664, 2, 2), (1683, 2, 2), (1702, 2, 14), (1712, 3, 3), (1751, 14, 2),
    (1782, 2, 2), (1801, 2, 2), (1820, 2, 14), (1824, 2, 3), (1834, 9, 0), (1855, 3, 3),
    (1888, 10, 2), (1909, 2, 2), (1922, 2, 2), (1935, 11, 16))

RESIZED_WIP = {
    # The SDK emits CWDE in random(int). The CD uses MOVSX EAX, AX.
    ABOUT_PROC: (
        {},
        '8b35142760f507b02b7ef6e90c2671d429a45ee0fafb034422a442e380a935e4',
        'f909ef06ef1cac91b97d7f34c8657607b0221d45faa14bd5b177cd19da2a69ad'),
    ABOUT_RANDOM: (
        {},
        'ca06cd3b6abc6ae202ee52161274e94cc7daff2242bab65986a560eb321fbb98',
        '3d646ff5252a6fdcc4753a72491b11f97363a7f954b4dc65bd62fa4105b34152'),
    '@Rafting@$bctr$qv': (
        {80: 82, 107: 109, 126: 128, 159: 161, 165: 167,
         184: 186, 217: 219, 223: 225, 242: 244, 266: 268,
         285: 287, 546: 549, 581: 585, 637: 643, 643: 649,
         676: 685, 720: 731, 737: 748, 754: 765, 771: 782,
         877: 888, 915: 926, 953: 964, 980: 991, 1008: 1019,
         1036: 1047, 1064: 1075, 1132: 1143, 1158: 1169, 1213: 1225,
         1232: 1244, 1288: 1300, 1346: 1358, 1368: 1380, 1390: 1402,
         1411: 1423, 1432: 1444, 1453: 1465, 1474: 1486, 1493: 1505},
        'e431d410714c0ed1c946787b924391ef64074420557fdd7a19bc22ad1be66877',
        '3023529725789dffb7ddd588fbb57979287c8f5237e376d3084b844b0e5ff50c'),
    '@Rafting@$bdtr$qv': (
        {30: 32, 59: 61, 79: 81, 96: 98, 120: 122,
         135: 137, 147: 149, 159: 161, 171: 173, 183: 185,
         195: 197, 207: 209, 219: 221, 231: 233, 243: 245,
         261: 263, 281: 283},
        '7b30eb4095a7556be1c26961fe92c267cc7f3c768369714abe45fbceb6bfc8b3',
        '99752ffca70f95fcdad7e8db4d160f2648806d119ef15544a650d2687a85cc5d'),
    '@Rafting@MoveLittleRaft$qui': (
        {127: 129, 219: 221, 271: 273, 315: 317},
        '690b6408036157a58397cd6b82bc7f13825d3011c06eb87a8d7374b1cc043aef',
        '620fd1a7f03a4b55b13a7ba98a5e89dd034959a3343887c7c24a16e4764d3e3b'),
    '@Rafting@AddRock$qv': (
        {111: 113, 140: 143, 230: 233, 240: 243, 265: 268, 291: 294},
        '400586112d4777c7b23de304faeada600e0ca1236fe8fcb9521604a02a8096fe',
        'a7870d798700d1393e27014927dbb36d301c824b9365817a08f5aab32828fbc8'),
    '@Rafting@MoveRocks$qui': (
        {639: 651, 963: 981, 971: 989, 1028: 1046, 1058: 1076,
         1132: 1150, 1189: 1207},
        'bad9094bfb5c8a15e76f0d3729681832fbf90340e488de270d8ac40187d5d9bc',
        '5c9ee0cdcd7f39a9325e194340902f36f2fe84b1300f3696589d91eaa456a848'),
    '@Rafting@CheckHit$qui': (
        {484: 488, 527: 531, 537: 542, 555: 560},
        'e4a19bad2aa4b950315a437993e293ed06446f8a4a45cf21fcfabee58e7405e2',
        '918395636a990b62496c934f032163164db2332468b5117490c776143f17583f'),
    '@Rafting@RaftMessageLoop$qui': (
        {227: 228, 337: 338, 484: 486, 508: 510, 521: 524,
         536: 539, 570: 574, 578: 582, 596: 600, 629: 633,
         682: 686, 746: 750, 806: 810, 814: 818, 868: 874,
         880: 886},
        '2ddc33fed1cdcbc3dff5b2a3afaa1af9073738105e343a2e7b36150b7d2b24e5',
        '6b03975c9646d6cc74a1708e94b01417869fe57893028c4868b047a887625aea'),
    RAFT_PROC: (
        {68: 67, 74: 73, 98: 97, 117: 125, 161: 170,
         173: 182, 186: 197, 211: 231, 222: 242, 249: 278,
         276: 314, 286: 325, 297: 336, 318: 366, 328: 376,
         334: 382, 369: 417, 377: 425, 392: 440, 398: 446,
         409: 457, 424: 472, 446: 493, 452: 499, 460: 507,
         479: 535, 500: 556, 525: 581, 534: 590, 546: 602,
         623: 679, 675: 731, 723: 779, 745: 800, 751: 806,
         766: 822, 803: 868, 826: 891, 835: 900, 849: 914},
        '30f848725c07f9e6ad947249b3d215eec3f1ab2896c5506a2d40370e5dcd5618',
        '10385c5eff60f62c7b153312bdf859d09c53124b4db535d1710e8f86094bd304'),
    TALK_PROC: (
        {72: 73, 78: 79, 83: 84, 91: 92, 115: 116, 121: 122,
         135: 136, 149: 150, 162: 163, 173: 174, 183: 184, 199: 200,
         211: 212, 222: 223, 235: 236, 259: 260, 294: 295, 308: 309,
         319: 320, 341: 342, 359: 360, 377: 378, 395: 396, 406: 407,
         430: 432, 448: 450, 466: 468, 484: 486, 502: 504, 520: 522,
         538: 540, 556: 558, 586: 594, 602: 610, 609: 617, 628: 636,
         653: 661, 678: 686, 728: 736, 782: 790, 794: 802, 810: 818,
         851: 859, 860: 868, 872: 880, 897: 905, 922: 930, 947: 955,
         972: 980, 997: 1005, 1022: 1030, 1037: 1045, 1046: 1054, 1052: 1060,
         1067: 1075, 1078: 1086, 1095: 1112, 1109: 1126, 1138: 1156, 1158: 1176,
         1178: 1196, 1198: 1216, 1218: 1236, 1238: 1256, 1258: 1276, 1274: 1292,
         1288: 1306, 1322: 1364, 1334: 1376, 1352: 1395, 1358: 1401, 1371: 1414,
         1390: 1433, 1405: 1448, 1411: 1454, 1419: 1462, 1428: 1471, 1458: 1501,
         1483: 1329, 1489: 1335, 1501: 1543, 1518: 1560, 1527: 1569, 1535: 1577,
         1543: 1585, 1571: 1622, 1596: 1647, 1611: 1662, 1630: 1525, 1636: 1531,
         1658: 1681, 1682: 1714, 1694: 1726, 1797: 1787, 1898: 1893, 1988: 1979,
         2006: 2039, 2063: 2106, 2108: 2151, 2123: 2166, 2131: 2174, 2152: 2195,
         2173: 2216, 2181: 2224},
        '01cabf8348d990327893884201b34080bb96bd9b9ebfa3343b9c329cdda7f304',
        '65dd3a6d141b84127febd0f0aa059a20fc8fe27741604e5cc213a107537c5bc2'),
    METHOD_PROC: (
        {69: 68, 75: 74, 83: 82, 376: 382, 384: 392, 392: 400,
         416: 424, 422: 430, 436: 444, 442: 450, 453: 461, 463: 471,
         479: 487, 491: 499, 502: 510, 515: 523, 539: 547, 563: 571,
         577: 585, 588: 596, 610: 618, 638: 646, 656: 664, 692: 700,
         717: 725, 742: 750, 767: 775, 792: 800, 817: 825, 842: 850,
         867: 875, 892: 900, 917: 925, 942: 950, 967: 975, 992: 1000,
         1017: 1025, 1032: 1040, 1048: 1056, 1066: 1074, 1078: 1086, 1093: 1101,
         1107: 1114, 1139: 1147, 1153: 1161, 1178: 1186, 1195: 1202, 1233: 1241,
         1247: 1255, 1272: 1280, 1289: 1296, 1327: 1335, 1341: 1349, 1366: 1374,
         1378: 1386, 1390: 1398, 1406: 1414, 1426: 1434, 1444: 1452, 1456: 1464,
         1469: 1475, 1501: 1517, 1521: 1537, 1541: 1557, 1561: 1577, 1581: 1597,
         1601: 1617, 1621: 1637, 1641: 1657, 1661: 1677, 1681: 1697, 1701: 1717,
         1721: 1737, 1741: 1757, 1761: 1777, 1775: 1791, 1809: 1849, 1821: 1861,
         1839: 1880, 1845: 1886, 1858: 1899, 1877: 1918, 1898: 1814, 1904: 1820,
         1916: 1957, 1933: 1974, 1942: 1983, 1950: 1991, 1962: 2003, 1981: 1939,
         1987: 1945, 2005: 2018, 2011: 2024, 2019: 2032, 2028: 2041, 2038: 2051,
         2060: 2073, 2084: 2106, 2096: 2118, 2287: 2196, 2476: 2387, 2653: 2564,
         2671: 2696, 2779: 2818, 2782: 2821, 2789: 2828, 2817: 2855, 2828: 2866,
         2849: 2759},
        '43ff95146d44552b4b87f4184eede6774eaa0358d08b515a87cecb8ccb2b123f',
        '574705959f598750e24df8bb3a5682c1cf80200e29177eb2d3e53601e9e128e2'),
    METHOD_HELP: (
        {68: 67, 74: 73, 81: 80, 103: 102, 121: 120, 152: 157,
         160: 167, 168: 175, 192: 199, 198: 205, 212: 219, 218: 225,
         229: 236, 239: 246, 255: 262, 267: 274, 278: 285, 291: 298,
         315: 322, 339: 346, 353: 360, 364: 371, 386: 393, 414: 421,
         435: 442, 460: 467, 475: 482, 484: 491, 490: 497, 505: 512,
         518: 523, 548: 562, 564: 578, 578: 592, 612: 650, 624: 662,
         641: 681, 647: 687, 660: 700, 679: 719, 700: 615, 706: 621,
         717: 757, 734: 774, 743: 783, 751: 791, 762: 802, 781: 740,
         787: 746, 805: 817, 811: 823, 819: 831, 828: 840, 838: 850,
         860: 872, 884: 905, 896: 917, 947: 968, 999: 1021, 1037: 1059,
         1064: 1085},
        '4d53db452b36137a9a3338e85e16a60a159430b79507cf22035f797f73d79f7a',
        '627ab0a53752c80a6013b772a58250ccbe151afcecf63709804aa1de4e0d9f6f'),
    ROUTE_PROC: (
        {68: 67, 74: 73, 79: 78, 87: 86, 111: 110, 117: 116,
         131: 130, 137: 136, 148: 147, 158: 157, 174: 173, 186: 185,
         197: 196, 210: 209, 234: 233, 258: 257, 272: 271, 283: 282,
         290: 289, 316: 315, 334: 333, 352: 351, 370: 369, 400: 405,
         416: 421, 423: 428, 445: 450, 473: 478, 521: 526, 546: 551,
         571: 576, 601: 606, 626: 631, 651: 656, 676: 681, 691: 696,
         704: 709, 734: 748, 754: 768, 774: 788, 794: 808, 808: 822,
         842: 880, 854: 892, 872: 911, 878: 917, 891: 930, 910: 949,
         925: 964, 931: 970, 939: 978, 948: 987, 958: 997, 983: 845,
         989: 851, 1000: 1038, 1017: 1055, 1026: 1064, 1034: 1072, 1045: 1083,
         1064: 1021, 1070: 1027, 1092: 1102, 1116: 1135, 1128: 1147, 1199: 1218,
         1265: 1285, 1321: 1341, 1337: 1357, 1386: 1416, 1407: 1437, 1438: 1468,
         1453: 1483, 1481: 1511, 1492: 1522, 1502: 1532, 1523: 1553},
        '555c0a4df7e6f96a339223a882cc78f1bcbe8a07ac9892b0bd5c74f8d3c036b3',
        '7984cfa0a9fab8772e471b0986890a4aec410d15228c97b2abd4a0beb6de6b85'),
    STATUS_PROC: (
        {68: 67, 74: 73, 105: 104, 135: 143, 151: 159, 165: 173,
         181: 189, 195: 203, 233: 265, 245: 277, 263: 296, 269: 302,
         282: 315, 301: 334, 322: 230, 328: 236, 339: 372, 356: 389,
         365: 398, 373: 406, 384: 417, 403: 355, 409: 361, 427: 432,
         433: 438, 441: 446, 450: 455, 473: 478, 521: 526, 533: 538,
         555: 560, 579: 593, 591: 605, 638: 652, 685: 700, 718: 733,
         751: 764},
        '4b799651bdf967d57196ff5138e0a575abb099570deb902464e3de27ed0cd43b',
        'e0aeec16fe13aca07f14104110bac65d552db82ee79cc9ff19193f583e9b7dd1'),
    REST_PROC: (
        {68: 67, 74: 73, 79: 78, 87: 86, 111: 110, 117: 116,
         131: 130, 145: 144, 158: 157, 169: 168, 179: 178, 195: 194,
         207: 206, 218: 217, 231: 230, 255: 254, 290: 289, 304: 303,
         315: 314, 337: 336, 365: 364, 383: 382, 393: 392, 415: 414,
         433: 432, 451: 450, 469: 468, 499: 504, 515: 520, 522: 527,
         543: 550, 568: 575, 593: 600, 618: 625, 645: 652, 660: 667,
         676: 681, 682: 687, 695: 700, 703: 708, 733: 747, 753: 767,
         773: 787, 789: 803, 803: 817, 819: 833, 833: 847, 865: 903,
         877: 915, 895: 934, 901: 940, 914: 953, 933: 972, 954: 868,
         960: 874, 971: 1010, 988: 1027, 997: 1036, 1005: 1044, 1016: 1055,
         1035: 993, 1041: 999, 1059: 1070, 1065: 1076, 1073: 1084, 1082: 1093,
         1092: 1103, 1133: 1146, 1157: 1179, 1169: 1191, 1217: 1239, 1254: 1276,
         1302: 1325, 1339: 1362, 1372: 1395, 1409: 1432, 1425: 1447, 1459: 1490,
         1471: 1502, 1484: 1515, 1494: 1525, 1515: 1546},
        '4b8c06d4ab97390e9db31638a4e377a615acc047bbc2b40714e705503df296be',
        'c0224aa962954f1cba6e2a29f7f3d63fac13d3b06e5d2500797083af401f0d1e'),
    RATIONS_PROC: (
        CHANGE_LOADER_SITES,
        '906cfc854ed906a6e55387353a4d9d26bf60246c08c571bcddb6b7e73af9d483',
        'd67504c27a6b8651a2fc9baa6cad71b3386247fb84e1cda9ee037431e5b3ba93'),
    PACE_PROC: (
        CHANGE_LOADER_SITES,
        'b19726d781764878194ec70f0c0b915550caa33b2a39584f39e6a08ce079d3b4',
        '5477fb1fa94f04f3df63b8552776ad34c36309394adbbfc2b457efbdaf8f2505'),
    EVENT_PROC: (
        {70: 72, 76: 78, 96: 95, 128: 137, 148: 157, 168: 177,
         188: 197, 208: 217, 228: 237, 248: 257, 268: 277, 284: 293,
         298: 307, 314: 323, 333: 342, 340: 349, 357: 367, 373: 383,
         382: 392, 393: 403, 407: 417, 439: 473, 451: 485, 469: 504,
         475: 510, 488: 523, 507: 542, 522: 557, 528: 563, 536: 571,
         545: 580, 575: 610, 600: 438, 606: 444, 632: 634, 638: 640,
         660: 666, 684: 699, 696: 711, 827: 781, 956: 915, 1074: 1029,
         1135: 1143, 1150: 1166, 1163: 1179, 1177: 1193, 1184: 1200, 1187: 1203,
         1194: 1210, 1230: 1245, 1241: 1256},
        '017c1504f4428d5321841f504e30c5095ed28b2f3254aab517acd9999bc73a1b',
        '179bda1a535c4d0f4f5d6423220267273f90c391af380f9638c61ae86e03cf72'),
    INIT_EVENT: (
        {353: 354, 381: 382, 395: 396, 406: 407, 417: 418, 426: 427, 437: 438, 448: 449, 459: 460,
         469: 470, 485: 486, 517: 518, 536: 537, 550: 551, 561: 562, 570: 571, 581: 582, 592: 593,
         603: 604, 613: 614, 636: 637, 655: 656, 669: 670, 680: 681, 702: 703, 714: 715, 723: 724,
         737: 738, 745: 746, 769: 771, 787: 789, 805: 807, 823: 825, 841: 843, 859: 861, 877: 879,
         895: 897, 913: 915, 943: 951, 959: 967, 966: 974, 984: 992, 1009: 1017, 1034: 1042,
         1059: 1067, 1084: 1092, 1109: 1117, 1134: 1142, 1159: 1167, 1196: 1204, 1230: 1238,
         1245: 1253, 1273: 1282, 1315: 1324, 1327: 1336, 1335: 1344, 1342: 1351, 1371: 1380,
         1382: 1391, 1411: 1421, 1433: 1444, 1439: 1450, 1458: 1469, 1480: 1491, 1497: 1508,
         1503: 1514, 1518: 1529},
        'b1f434ce6240320a7b1f7255ff08946ad3754b7c9dd28685059a795e98d64051',
        '5a2ee418f68c6436eceb4a44a801cc67057561d48f0509da676b811fb76fd16a'),
    PAINT_EVENT: (
        {90: 99, 116: 126, 133: 143, 147: 156, 186: 196, 200: 209,
         253: 263, 263: 273, 275: 285, 295: 305, 310: 320, 330: 340,
         342: 352},
        '4ef2bba53860a78460f47ad746abc0259647c3f69b253878da6bab1b7a747e71',
        '4906f797e4c933728a697adfae4c60c10c6a95703f454ae632b4353d5f651c6b'),
    '@DROPDLGPROC$QUIUSUSL': (
        {68: 67, 74: 73, 102: 101, 132: 140, 152: 160,
         172: 180, 188: 196, 202: 210, 218: 226, 232: 240,
         264: 296, 276: 308, 294: 327, 300: 333, 313: 346,
         332: 365, 353: 261, 359: 267, 370: 403, 387: 420,
         396: 429, 404: 437, 415: 448, 434: 386, 440: 392,
         458: 463, 464: 469, 472: 477, 481: 486, 491: 496,
         573: 578, 601: 608, 625: 641, 637: 653, 685: 701,
         722: 738, 770: 787, 807: 824, 840: 857, 877: 894,
         893: 910, 950: 976, 972: 998, 996: 1022, 1022: 1048,
         1028: 1054},
        '2d2c931c898e1a6967dd58e499ce6d26e8f8547e0301bd970aa67d92f6489e51',
        '7a8480b1762d48e75ba5cd1a6e1e7595fd98d774cab7a4d059ed77216757e715'),
    '@InitDropDlg$quin8DropInfo': (
        {1581: 1587, 1597: 1603, 1604: 1610, 1625: 1631, 1650: 1656,
         1675: 1681, 1700: 1706, 1727: 1733, 1736: 1742, 1742: 1748,
         1757: 1763},
        '6e261f50e80679cf54f84b71c4ce8179f1eda82ac27ded2338ba56c62614535f',
        'dad26c11abbaa24ea451480307331e141a21ce32cc52b78bfb35c310213c9e6e'),
    '@GetDropChoice$quin8DropInfo': (
        {133: 134, 170: 171, 189: 190, 208: 209, 254: 255,
         287: 288, 311: 312, 330: 331, 367: 368, 386: 387,
         405: 406, 442: 443, 461: 462, 480: 481, 517: 518,
         536: 537, 555: 556, 593: 594, 621: 622, 640: 641,
         655: 656, 675: 676, 691: 692, 710: 711, 728: 729,
         747: 748, 772: 773},
        '06056839b662b3b7b59ae052f8a6db29d20d5e011f8dd3ba8b9f0a82470c7d0a',
        '62f9f950c87c0b63116c88789ce6970641d4be0c7b6dfebe21d0921d5930bc90'),
    INTRO_PROC: (
        {68: 67, 74: 73, 79: 78, 87: 86, 111: 110,
         117: 116, 131: 130, 137: 136, 148: 147, 186: 185,
         197: 196, 283: 282, 298: 297, 316: 315, 334: 333,
         352: 351, 370: 369, 378: 377, 400: 399, 406: 405,
         417: 416, 432: 431, 444: 443, 452: 451, 460: 459,
         468: 467, 490: 489, 508: 507, 526: 525, 544: 543,
         562: 561, 580: 579, 610: 615, 626: 631, 633: 638,
         654: 661, 679: 686, 704: 711, 729: 736, 754: 761,
         779: 786, 794: 801, 803: 810, 809: 816, 824: 831,
         837: 842, 869: 884, 889: 904, 909: 924, 929: 944,
         949: 964, 965: 980, 979: 994, 999: 1014, 1005: 1020,
         1018: 1033, 1037: 1052, 1052: 1067, 1058: 1073, 1066: 1081,
         1075: 1090, 1105: 1120, 1122: 1137, 1139: 1154, 1148: 1163,
         1156: 1171, 1167: 1182, 1186: 1200, 1192: 1206, 1214: 1225,
         1238: 1258, 1250: 1270, 1353: 1331, 1454: 1437, 1544: 1523,
         1595: 1619, 1601: 1625, 1628: 1652, 1636: 1660, 1661: 1807,
         1667: 1813, 1694: 1840, 1702: 1848, 1711: 1669, 1719: 1677,
         1744: 1703, 1750: 1709, 1761: 1720, 1776: 1735, 1788: 1747,
         1796: 1755, 1804: 1763, 1823: 1781, 1829: 1787, 1839: 1863},
        '48098399d61b43c61eaa2081d3158849570969e7617c291eb8700a76b9d9c7c5',
        '0cc8d69892cc87e73bf882b196c0ba42d4e2c1bcf83012a8f4631d46c86c1492'),
    START_DATE_PROC: (
        {68: 67, 74: 73, 92: 91, 106: 105, 138: 147, 158: 167, 178: 187, 198: 207, 218: 227,
         238: 247, 258: 267, 278: 287, 298: 307, 318: 327, 338: 347, 358: 367, 378: 387, 398: 407,
         418: 427, 438: 447, 458: 467, 478: 487, 494: 503, 508: 517, 525: 534, 548: 556, 558: 568,
         570: 580, 576: 586, 594: 606, 619: 630, 625: 636, 636: 647, 653: 664, 662: 673, 670: 681,
         678: 689, 706: 726, 720: 740, 739: 758, 745: 764, 762: 779, 768: 785, 778: 795, 787: 804,
         795: 812, 817: 834, 841: 867, 853: 879, 1084: 953, 1313: 1189, 1530: 1404, 1590: 1623,
         1599: 1632, 1613: 1646, 1619: 1652, 1644: 1677, 1652: 1685, 1666: 1699, 1674: 1707,
         1702: 1735},
        '07e6bec268309ff04e791bbeab9dae8b319215ede0281b520a098eb55b2c4dcf',
        '9b90157c4d4cada8fa0d89ac3cf1b60935307a0fe38e774fd9ff4deeccd13732'),
    WELCOME_PROC: (
        {126: 136, 146: 156, 166: 176, 186: 196, 206: 216, 226: 236, 246: 256, 266: 276, 282: 292,
         296: 306, 313: 323, 342: 353, 354: 365, 382: 394, 388: 400, 396: 408, 415: 436, 430: 451,
         447: 468, 456: 477, 464: 485, 486: 507, 500: 521, 519: 539, 525: 545, 543: 560, 549: 566,
         559: 576, 567: 584, 576: 593, 598: 615, 622: 648, 634: 660, 755: 720, 874: 844, 982: 948,
         1027: 1053, 1035: 1061, 1049: 1075, 1057: 1083, 1069: 1095, 1083: 1109, 1089: 1115,
         1119: 1144},
        'c58bd8fe9b44b316f982daa5ae67aa264708f710dc12f8089f9f7f2ef12b24a6',
        '8a248923b06f92a94ca76fd7bab42f7c029b0577c80afd5d8cb8f8b3f7a8d4b8'),
    # STORE.CPP. BC5 retains far return values in DX:AX, shares the
    # cursor and button draws at different call sites and shortens the
    # quantity checks. The table and call displacements remain in the hashes.
    STORE_PROC: (
        {68: 67, 74: 73, 103: 102, 134: 137, 155: 158, 166: 169, 198: 211, 218: 231, 238: 251,
         258: 271, 278: 291, 298: 311, 314: 327, 328: 341, 342: 355, 355: 368, 381: 393, 391: 412,
         403: 424, 409: 399, 425: 441, 440: 456, 446: 462, 454: 470, 463: 479, 549: 565, 580: 597,
         586: 603, 597: 614, 614: 631, 623: 640, 631: 648, 639: 656, 667: 693, 692: 718, 703: 729,
         722: 747, 728: 753, 749: 772, 773: 805, 785: 817, 888: 878, 989: 984, 1079: 1070,
         1154: 1187, 1190: 1223, 1204: 1237, 1210: 1243, 1229: 1262, 1244: 1277, 1256: 1289,
         1270: 1303, 1276: 1309, 1290: 1323, 1293: 1326, 1300: 1333, 1331: 1363, 1340: 1372,
         1355: 1386, 1376: 1407},
        'b6d829d84dc33c3c1c1b424a99b9c628859329ae935f7f3fcf0254936f2b7e3b',
        '4a28c7a087a3f6f2bceae53e31b96056d09011888042dd8138b656596f67cd9f'),
    STORE_INFO: (
        {},
        'f8248a730169f9e75b8937dd5cb35f7ff1b406fcff4dce45fe5eaba6e94833fb',
        'd12ecf8a1c85337ebeb536b79a4305978ce656894f198fb8e4589ae2fbfefadc'),
    STORE_EXPLAIN: (
        {},
        'ccba6839590fc65567af24b275dc29842217ca07cbd834af565aa3c346726ada',
        '54628f7d4bdc61528d12109ca10a30e7a6d0acc97343a812f00a5021e9b37d99'),
    # TITLE.CPP. Each resized function remains uncredited. Locate calls
    # in the NE relocation table using the instruction spans below.
    TITLE_PROC: (
        {}, '7a25d2bc8474802972e21175e5a971e2cb04d1c931a500eeee545eb238797b47',
        'c4f4c7936e2e9eac66da7745bcd6aba73648bfa6378591176a67c45d830f8718'),
    TITLE_LEGENDS: (
        {}, '8288ad88d8af2e84d67a34b806600d43c158f9803ed110915f1d6652e1b82b61',
        '90afdd83315dbdc768bebc5fe904fe7857efd23341bd77911afabcfc9a35eca5'),
    TITLE_INIT: (
        {}, 'be72beb21a98e81da504fde0829ed318c827d5be1cc9655ae859978a6c4b2c9b',
        '4ef1a2def8205cacacaa9621dbe930e6dc8675789d9da9156ca725e3c77f51bb'),
    TITLE_PAINT: (
        {}, '7b848be7486c2e51a2ccadaddfdba25bb57a4d797855075d7db8e7c0f0c443d9',
        'b45a5abc5d5abde12c1ed4fb9e7ccf75e2a8f0dc7e6e9a43a73fa8699df228d1'),
    # STORE.CPP. Short conditional branches over near jumps become
    # near conditionals in BC5. The two loops also use LEA for control
    # IDs. The subtotal assignment stores the two return words separately.
    '@FillStoreFields$quii': (
        {163: 164, 180: 181, 192: 193, 203: 204, 217: 218, 234: 235, 246: 247, 257: 258, 271: 272,
         288: 289, 300: 301, 311: 312, 325: 326, 342: 343, 354: 355, 365: 366, 379: 380, 396: 397,
         408: 409, 419: 420, 433: 434, 450: 451, 462: 463, 473: 474, 487: 488, 512: 513, 522: 523,
         536: 537, 559: 560, 568: 569, 580: 581, 591: 592, 605: 606, 628: 629, 637: 638, 649: 650,
         660: 661, 674: 675, 697: 698, 715: 716, 727: 728, 738: 739, 752: 753, 775: 776, 784: 785,
         796: 797, 807: 808, 821: 822, 844: 845, 853: 854, 865: 866, 876: 877, 890: 891, 913: 914,
         922: 923, 934: 935, 945: 946, 959: 960, 982: 983, 991: 992, 1003: 1004, 1014: 1015,
         1040: 1042, 1051: 1054, 1062: 1065, 1201: 1204, 1212: 1216, 1223: 1227, 1244: 1249,
         1278: 1283, 1318: 1323, 1327: 1332, 1338: 1343},
        '3f30f6bf18fb712177185841d0c43a8d00ad5f6adc72393885d3c42485a90247',
        '606c3a0c1612ff34f568f1cfa26199832e0c6b3c677a0e4eeb988298af3effe2'),
    '@InitStoreDlg$quii': (
        {160: 161, 178: 179, 196: 197, 214: 215, 232: 233, 250: 251, 268: 269, 286: 287, 322: 323,
         338: 339, 345: 346, 366: 367, 391: 392, 416: 417, 441: 442, 466: 467, 491: 492, 516: 517,
         563: 564, 588: 589, 603: 604},
        '666deef020d9c50a42993ab7ca67ce35121e9113513104140262a8f6bfdb63e8',
        '350b98f1ad9e06d299fafae8b9d4eb52e7b7fa30ee5a4b3a0fe11443e8250873'),
    '@UpdateStoreTotals$qui': (
        {50: 51, 73: 75, 122: 125, 200: 203, 211: 215, 222: 226, 303: 308, 312: 317, 323: 328},
        '85b347702068bf0df826f13aa3b1a1b6ac05080d064ac623703de1f1de90a562',
        'd2848efa7ff3e1d08ddc9bafae9ee1602eb155cbdbb2e15ff245b37d4d556fed'),
    WHO_AM_I: (
        {71: 73, 103: 115, 123: 135, 143: 155, 163: 175, 183: 195, 203: 215, 219: 231, 233: 245,
         247: 259, 260: 272, 281: 293, 313: 321, 323: 340, 335: 352, 341: 327, 361: 374, 367: 380,
         376: 389, 399: 412, 407: 420, 438: 452, 444: 458, 470: 483, 476: 489, 497: 508, 521: 541,
         533: 553, 636: 614, 737: 720, 827: 806, 864: 886, 867: 889, 874: 896, 905: 926, 930: 951,
         940: 961, 963: 984, 975: 996, 981: 1002, 989: 1010, 1003: 1024, 1009: 1030, 1018: 1039,
         1032: 1053, 1038: 1059, 1058: 1079, 1070: 1091, 1084: 1105, 1098: 1119, 1112: 1133,
         1126: 1147, 1132: 1153, 1140: 1160, 1152: 1172, 1166: 1186, 1180: 1200, 1194: 1214,
         1208: 1228, 1214: 1234},
        'fe65ff1707c9a8b68e01a169adc6a08a0f5cf9ccb69f53db91711a7664d728cb',
        'a70421980875b62903aff77b9e1fa872c938aa554f5057823740ba86d9c18bdc'),
    '@GetWhoAmIInfo$qui': (
        {175: 176, 188: 189, 232: 233, 259: 260, 289: 290, 308: 309, 334: 336, 348: 350, 366:
         368},
        '870e8aef19edf14a69d39bc3ff267106f2f396b1fa76b794b274a7e2dff60902',
        'f4651eaa32944f06395c0a17cd0ac6c17e6ec34394ac899c861b58345aa0d2d7'),
    '@InitWhoAmIDlg$qui': (
        {183: 184, 213: 215, 237: 239, 255: 257, 273: 275, 294: 296, 318: 321, 329: 333, 340: 344,
         355: 359, 369: 373, 385: 390, 400: 405, 410: 415, 431: 437, 445: 451, 459: 465, 481: 490,
         499: 508, 517: 526, 535: 544, 553: 562, 571: 580, 589: 598, 619: 634, 635: 650, 642: 657,
         663: 678, 688: 703, 713: 728, 738: 753, 763: 778, 788: 803, 813: 828, 828: 843, 837: 852,
         843: 858},
        'dbdc1869e70ed73a74c0c31a328bfac45446d3645f22ba54c046f08077fa8e38',
        '8ab7171c9aad2497a6c83f1cf76d7ebcd432527d5b2551e2dd3384c81f5ecaa0'),
    '@PaintWhoAmIDlg$qui': (
        {88: 97, 102: 111, 113: 122, 122: 131, 133: 142, 156: 165, 198: 207, 209: 218, 226: 235,
         250: 261, 261: 272, 286: 299, 304: 317, 316: 329, 329: 342, 347: 360, 356: 369, 364: 377,
         370: 383, 376: 389, 385: 398, 398: 411, 404: 417, 415: 428},
        'e1a35db2327019e439ec126e8b7161be03996ec6bc2f745f1f57f91447ba6ebe',
        'ffaf0630d6f901e9dade0ddb8e27f305328c6da6eacd0da03154d943735dcb5c'),
    WHO_AM_I_EXPLAIN: (
        {65: 64, 71: 70, 80: 79, 88: 87, 112: 111, 118: 117, 132: 131, 138: 137, 149: 148, 159: 158,
         175: 174, 187: 186, 198: 197, 211: 210, 235: 234, 259: 258, 273: 272, 284: 283, 302: 301,
         330: 329, 358: 357, 386: 385, 414: 413, 439: 438, 456: 455, 478: 477, 490: 489, 501: 500,
         515: 514, 533: 532, 545: 544, 556: 555, 570: 569, 588: 587, 600: 599, 611: 610, 625: 624,
         643: 642, 655: 654, 666: 665, 680: 679, 698: 697, 710: 709, 721: 720, 735: 734, 753: 752,
         765: 764, 776: 775, 790: 789, 808: 807, 820: 819, 831: 830, 845: 844, 863: 862, 875: 874,
         886: 885, 893: 892, 915: 914, 933: 932, 963: 968, 979: 984, 986: 991, 1006: 1014,
         1031: 1039, 1046: 1054, 1055: 1063, 1061: 1069, 1076: 1084, 1087: 1094, 1117: 1133,
         1133: 1149, 1147: 1163, 1169: 1185, 1200: 1217, 1214: 1231, 1237: 1256, 1245: 1264,
         1255: 1274, 1320: 1339, 1330: 1349, 1341: 1360, 1366: 1384, 1372: 1390, 1383: 1401,
         1400: 1418, 1409: 1427, 1417: 1435, 1428: 1446, 1445: 1463, 1456: 1474, 1475: 1492,
         1481: 1498, 1503: 1517, 1527: 1550, 1539: 1562, 1587: 1610, 1635: 1659, 1669: 1693,
         1693: 1716},
        '48bfd6828c4e51df6410740b05396971fd53fa26db02dbd271dcd5c7bbfdbd92',
        '61ad6a08e0e673f1d5e91991632e2558068d52825a2942aa8c5e79fc29add6dd'),
    # BC5 shares calls at different ends of the menu switches. The
    # dialog and callback references still identify the same targets.
    '@MainWindow@ProcessEditMenu$quil': (
        {110: 70},
        '0833874a8e9fd4c087fc97f31c107d1760d6d6b54a9c318053498e89a663420b',
        '4a73fa5e95d50de4a1e776f6d3780fced7caeafd9825532439bfcdba9f9329ab'),
    '@MainWindow@ProcessFileMenu$quil': (
        {117: 116, 168: 166, 187: 193, 212: 218, 219: 225, 231: 237, 252: 258, 264: 270, 284: 290,
         305: 311, 317: 323, 338: 344, 350: 356, 370: 376, 391: 397, 432: 437, 486: 489,
         527: 529},
        '557e569be49b7f68955b18915d80cfc974faec8d03af40b22f1a6380e32942fe',
        '0ef33f3c7cbdb4245325c3b009a406e94ed34f9fee30ef288d8e7ba29f94c969'),
    '@MainWindow@ProcessGameMenu$quil': (
        {34: 35, 37: 38, 44: 45, 98: 127, 101: 130, 108: 137, 131: 159, 134: 162, 141: 169,
         175: 202, 186: 213, 195: 222, 216: 243, 223: 250, 226: 253, 233: 260, 267: 78, 278: 89},
        '3d26c45d88ad162cb9215720a7fde03b2f5cc7af91750a01b334f99c93343973',
        '6c05f81920075b4054a28754cc6f0121e2d0f3b009dabb48e9335243706fbeea'),
    '@MainWindow@ProcessHelpMenu$quil': (
        {80: 49, 87: 86, 90: 89, 97: 96, 131: 129, 142: 140},
        '49737759c17ab47bf8fd3926fd0a305f6860eb26803ee4023881da2e9ec60e1a',
        '0f423be9876ea89b64106ab47ba51a7921302e1dab33dfdf26d3b4130ab4010e'),
    '@MainWindow@SetMenus$qui': (
        {54: 55, 64: 65, 74: 75, 84: 85, 94: 95, 112: 118, 122: 128, 132: 138, 150: 156, 160: 166,
         170: 176, 187: 204, 197: 214, 207: 224, 217: 234, 235: 252, 245: 262, 255: 272, 265: 282,
         285: 302, 295: 312, 305: 322, 326: 340, 336: 350, 346: 360, 356: 370, 366: 380, 376: 105,
         407: 417, 417: 427, 427: 437, 437: 447, 447: 457, 457: 467, 468: 478, 479: 489, 490: 500,
         515: 530, 525: 540, 535: 550, 545: 560, 555: 570, 565: 580, 576: 591, 587: 602, 598: 613,
         609: 511, 635: 646, 661: 673, 682: 694, 702: 714, 722: 728, 732: 738, 749: 755, 759: 765,
         769: 775, 776: 782, 797: 803, 809: 815, 819: 825, 829: 835, 839: 845, 849: 855},
        'a3062211999aa5c1b24f66fa61454c4cc20c2fcfaf660ad73ad04098da5c6461',
        'a7a0e128b346870fb42b2df2007f5b499818adde5264262ebf5b6e881b23c12b'),
    '@CenterX$qm7tagRECT': (
        (),
        '7a81c2c0c9222c4b3de727391b9fc422054665478952b2bff8eb7e24961084d5',
        'eae82c41dec378c904b0d867ee20bc1bbdc78cf094f32c3e82d485946b075a5b'),
    '@CenterY$qm7tagRECT': (
        (),
        'bb7cae639bcd67b1e66098f589a7d375a7dea1b8096c4634cd8bfbe9da30f66a',
        '9f6a7360384cb5ad78c4c7d429e7f428ec3b761be86d004fdcbda639560328c6'),
    '@CGrave@GraveToday$qv': (
        (),
        '34bc5552e25cc543d6129dfd3c4455b94d78d3033a3cce08682281b6d5475162',
        'f05e282751b57101d0283d4d0319c2a41686038952b62b96b5a469c1532b1265'),
    # HUNTING.CPP. Resource pointers, 32-bit timer values, and shared branches.
    '@Hunt@$bctr$qv': (
        {27: 26, 194: 190, 215: 211, 275: 271, 329: 318,
         349: 338, 369: 359, 388: 378, 430: 420, 436: 426,
         455: 445, 497: 487, 503: 493, 522: 512, 564: 554,
         570: 560, 589: 579, 631: 621, 637: 627, 656: 646,
         689: 679, 695: 685, 714: 704, 756: 746, 762: 752,
         781: 771, 831: 821, 867: 857, 1092: 1076, 1098: 1082,
         1133: 1117, 1196: 1181, 1202: 1187, 1239: 1224, 1296: 1283},
        '751d00c48eaf3c75f69335382ccacc0b01e153c818e23c8242947ce97222325f',
        '4955ecb66d292e25dcc8e64ae2352516353cf01a802f95f34cf8c58b3ec90d32'),
    '@Hunt@$bdtr$qv': (
        {},
        'ce247d85b2e08d602df719240bae3443efc3df1035f53aee3773d47db0a8d2b1',
        'db114eb2de6c3ad4a3daa0042077fe7989881d254358de70e5326bef7179833a'),
    '@Hunt@AddAnimal$qv': (
        {250: 252, 277: 279, 313: 315, 340: 342, 470: 468,
         500: 498, 555: 553, 647: 643, 749: 745, 779: 775,
         810: 806, 851: 847, 880: 876, 917: 913, 995: 991,
         1083: 1079, 1111: 1107},
        '230628758216a1e608f78beffd12cea0b6653fbd15c830b4f26759762b7f8dca',
        '28f57156134e45129f650bf789872a01797599fd31fd60e11b2aa480006e3b46'),
    '@Hunt@CheckAnimalBounds$qi': (
        {276: 292, 367: 382, 431: 446, 519: 534, 610: 625,
         701: 716, 792: 807, 856: 871, 944: 959, 1035: 1050,
         1110: 1125, 1198: 1213, 1259: 1274, 1347: 1362, 1408: 1423,
         1496: 1511, 1557: 1572, 1645: 1660, 1706: 1721, 1794: 1809,
         1895: 1910, 1982: 1997, 2069: 2084, 2130: 2145, 2218: 2233,
         2279: 2294, 2367: 2382, 2441: 2456, 2529: 2544, 2589: 2604,
         2677: 2692, 2737: 2752, 2825: 2840, 2885: 2900, 2973: 2988,
         3033: 3048, 3121: 3136},
        'e1410da0c3c5e93b30916a83fee6203f81813bc04b546c144147b849839ed4c3',
        '450484b0da8f0f6d4499c4b363317baf2d61128770d25dd8e605d2ee71b0f551'),
    '@Hunt@CheckWater$qi': (
        {},
        'a344c52ebd9a922e73ff7d8300cb4a59bc78bdc9edadf2b06793b01f6ee1cc5c',
        'afaa3ac9c5dfb51427598e2bd5b92c76b60cb4ea2dfa9cefa2f4a8ab5c39e018'),
    '@Hunt@MoveAnimal$qui': (
        {120: 121, 175: 180, 208: 213, 241: 246, 274: 279,
         290: 295, 433: 444, 505: 516, 586: 597, 620: 631,
         1021: 1032, 1049: 1060, 1079: 1090, 1116: 1129, 1134: 1147,
         1153: 1168, 1171: 1186, 1220: 1235, 1305: 1320, 1337: 1352,
         1394: 1409, 1471: 1486, 1489: 1504, 1522: 1537, 1552: 1567,
         1562: 1577, 1589: 1604, 1602: 1617, 1635: 1650, 1663: 1678,
         1677: 1692, 1707: 1722, 1751: 1766, 1769: 1784, 1802: 1817,
         1832: 1847, 1842: 1857, 1869: 1884, 1882: 1897, 1915: 1930,
         1943: 1958, 1973: 1988, 2001: 2016, 2032: 2047, 2046: 2061,
         2076: 2091, 2120: 2135, 2184: 2199, 2232: 2244, 2260: 2272,
         2290: 2302, 2334: 2346, 2395: 2407, 2503: 2515, 2743: 2746,
         2780: 2783, 2808: 2811, 2882: 2885, 2942: 2945},
        'ea34bf612990f816daa776e97fc47713588eed58de0ddc8b2560b1d5414bc44b',
        '30307f0f77119b678f5d89f58080bb1755d4c2094e0dd624764abf5c0596c27f'),
    '@Hunt@MoveBullet$qui': (
        {},
        '9cdd3314e72c48bda08e10398ba3486d0aeb586d5b595e05438b9d2a50fcb2e2',
        'd63478998905790684f155aba0a0acd9a7465764a64a10744d3debe63a796a41'),
    '@Hunt@FireGun$qv': (
        {113: 114, 131: 132, 163: 164, 205: 206, 264: 265,
         294: 295, 333: 334, 405: 406, 435: 436, 466: 467,
         496: 497, 526: 527, 695: 696, 805: 813, 838: 846,
         871: 879, 906: 914, 987: 995, 1021: 1029, 1047: 1057,
         1065: 1075, 1084: 1094},
        '51ddb7245fdbc9baccce21953d798aa81d7df87c023d12ec68627cc27021eb2d',
        '9b3fd0029351699a1427f20a072368daf9bc0f4d3329e1b464d4f421d4db0ee2'),
    '@Hunt@CheckHit$qv': (
        {},
        'ec727e0c8f03cbdfdfeee7d890a7d2b1bee0dc8cdfa1cd5acd9aeea06ca75843',
        'dca294919768b2cba04cf8d4b2e8db67684d9145bc2e288427f619101b24fb70'),
    '@Hunt@HuntMessageLoop$qui': (
        {56: 58, 97: 99, 114: 116, 131: 133, 145: 147,
         155: 157, 173: 175, 270: 274},
        '422a98712d63a124eb08454933a749ae49da1c9831928ace3483fea7aa2bfb3c',
        '1bf9075b39925b3e58325a2dc30ec27525d330b28999ad03601a92c2280eda74'),
    '@HUNTDLGPROC$QUIUIUIL': (
        {68: 67, 74: 73, 93: 92, 112: 120, 125: 142, 139: 156, 170: 185, 178: 193, 203: 228,
         234: 269, 255: 292, 299: 345, 378: 424, 435: 495, 451: 511, 468: 530, 529: 600, 540: 611,
         555: 626, 570: 641, 576: 647, 601: 671, 607: 677, 615: 685, 635: 714, 648: 727, 675: 754,
         688: 767, 747: 825, 753: 831, 764: 842, 848: 936, 886: 975, 932: 1021, 970: 1059,
         1021: 1110, 1053: 1151, 1065: 1163, 1136: 1234, 1202: 1301, 1258: 1357, 1274: 1373,
         1309: 1417, 1363: 1471, 1378: 1486, 1384: 1492, 1398: 1506, 1409: 1517},
        '836362dbe705e87e7bcf0dfec92a83d6280da11ea1b0a43f62ab97743da00da9',
        'bba8d909556c2a4a833d7f8a71c5fb685a22e79fe10ff3b15483c72d92265eda'),
    # HUNTING.CPP. BC5 shares the later return in AnimalChance and
    # changes the final jump in InsertObject. Background dispatches
    # case 3 directly to the default case.
    '@PaintHuntDlg$qui': (
        {39: 48, 53: 62, 59: 68, 91: 100, 129: 139, 168: 178, 191: 201},
        '15f14d1350d09725d7b563e6a5f314a696bb3fd7bf4e144e0ad2b33b5e1d2872',
        '16532be95eff638cc0bca842e8ec7252c70b307c998d3079f4205a6c136320c0'),
    '@Hunt@AnimalChance$qi': (
        {90: 89, 136: 135, 186: 185, 201: 200, 224: 228},
        '1902945e825910f59ce60be1f7413ce8fdac8aa812b39c6d750d1bb43a5bf35d',
        'bd4ac53a4b97da5e15fcad7387c232c93e3af8982198442098eb3536dbd86c0c'),
    '@Hunt@InsertObject$qi': (
        {},
        'b8fc59ceda47d85a5628e58a2d4ca6e5b2d45b9c3a18011302d27aa7146a99b7',
        '0d5ab85568a76fef55338b871e159072dd1458450db79cff0687557d62b4bb60'),
    '@Hunt@Background$qv': (
        {},
        '94c9654eee032b5360debad126012ba55afaf327eb69d4a16f93d43538b69d6e',
        '45c4ae9b540097edd5decc059ecc94d6de02f7a070a04f8547827ccb8e834416'),
    # LOADSAVE.CPP. BC5 folds the near journal subscript into the store,
    # uses 386 conditional branches and calculates extension pointers in
    # 16-bit words. Verify every moved loader site and both complete bodies.
    '@LoadGame$qui': (
        {220: 221, 242: 244, 262: 264, 281: 285, 302: 306, 310: 314, 333: 337, 346: 350,
         363: 367, 390: 394, 405: 409, 429: 433, 442: 446, 453: 458, 484: 488, 518: 522,
         552: 556},
        '7d77a70ee2687c5c15710fc51f1118c7f80742773989da53b6969b84dfa7bdf6',
        '1ad023b864ee3442fda0fdf9bdf52af7463cc46af793154549ae9576df108103'),
    '@GetLogSize$qv': (
        {58: 60, 76: 78, 93: 95, 108: 110},
        '253b00e40178c93ffe7f321d9ac206c7bad1ccc3f8e14aae3d5a774f7f77dc5d',
        '46350c74d7045443a813d3501eea690b4c34b386f4d1169df4f9c65102fdba78'),
    '@SaveGame$qui': (
        {236: 237, 304: 306, 334: 339, 351: 356, 388: 394, 412: 418, 428: 434, 442: 448,
         451: 457, 469: 475, 488: 494, 497: 503, 503: 509, 539: 545, 573: 579},
        '4c823cabe15cacf32a69adb8c9961cc90f971b493ca28bc6b5b315d6cf0c32d3',
        'ad49ed1e584db6ce2600d5cb5480b2fc076d26de87b5502a64ebe5ebffd3091a'),
    '@ExportLog$qui': (
        {269: 270, 299: 303, 316: 320, 353: 358, 376: 381, 388: 393, 398: 403, 407: 412,
         425: 430, 449: 454, 458: 463, 467: 472, 473: 478},
        '3535cfec7359cc9c85bc2621f0d4083880b99ffac30910dd1a2af5a9e7fc4436',
        'de8fe29bb0f9d2fb3d4f4b26df4bc5af3ebcaf998724c4afc8ae7e1fc9e6c555'),
    '@MainWindow@CheckLogSave$qv': (
        {},
        'effc6b4e27fabc64e8779d9d87c7fbaf1cc49e6310a941ee970961e6d3e29dcf',
        'e3740946d4bcca28cc1f0c934db7a3627ff6f0a9df38d119ac53205607c9ab39'),
    SIM_SPEED_PROC: (
        {351: 356},
        '6f8671f7c9de34ec3bf39d1eb8a6685ac05b4793fe7caf6f16c12400945124c7',
        'b5f854729a50b61b2f38126e4cb522894d55463607fbff3ae86c3b35ba065a2f'),
    HUNT_TIME_PROC: (
        {43: 44, 49: 50, 60: 61, 70: 71, 86: 87, 98: 99, 109: 110, 122: 123,
         146: 147, 170: 171, 184: 185, 195: 196, 215: 216, 285: 288,
         303: 306, 321: 324, 354: 357, 383: 386, 390: 393},
        '1e58a74fe9b78f7ab75bd7bbddfc26be2bfe4080d77da70e9325390465a3c116',
        '8b4195938c09d2a611fcc78d7d2ad3ed1856ae06aac5ebd56292c9f6c233c77c'),
    '@CSupplyList@FillInSupplies$qnzc': (
        {213: 215},
        '8fe6fe47caa07c4ead32f9c497b06cc2697ec865788d7345f58ebab0fb69b511',
        '2d1b11945b91f526413ba9a343a69b70d25edadfc2814a975a283762759b5529'),
    '@CSupplyList@CantCarry$qss': (
        {207: 223},
        '55c95bb8c57ebba9f5c4549712ae3994e42ba54f84ac552969e45b4be6e1ad9f',
        '0fadac8155998ce0d05ca049b9885414984cb4606bbab5901f4eeab1a0764305'),
    FILL_MESSAGE: (
        {665: 661, 700: 696, 722: 718, 736: 732, 748: 744},
        'd97bf38db31fea8283ba371625cc1aeebb5cb24723241a347df7a5d16203b71b',
        'aa3cb3e44a8612b20474888dae3726371de96a28634287b6fe05386d8ad00939'),
    TRAVEL_CROSSING: (
        (),
        '42ee4b1c9b5fc542cbbb3ca459a642e79366308deb851934fc97e33392024b61',
        'c40d7c4e307c38b6df30462527c4ac3f39dcdcd6209899fae22eaf84bc6ea147'),
    TRAVEL_DLG: (
        (),
        'a3cc7eaef2ea551c40dff30ab659c57c86b3fdfde6ef0e0020c404f5597de613',
        '953264d4c043f27f1c68ee6ee3b62a929738f80349b90c665f0a8494db592c89'),
    TRAVEL_COMMAND: (
        (),
        'e1b3d0176ffc453e2a15c27953e64be41a64c68a6e3d3c36ab0a99d38148a88e',
        '726b8bec105b1b52b96cfcbe91d5de6df2e03b87786b83020752d9f31e13e73f'),
    # BC5 tests a single flag byte in the wagon setters, reads long
    # values in two halves and avoids several temporary stack saves.
    '@CUserGame@SetOxen$qs': (
        {37: 38},
        'f8cc6696bf3fbaf89541e2b6e45624549e1ddb744ee798c08a357be2d6e8b4c0',
        '6a9a77dd69f4bc1fb547163e7b5098f9a5784bec0252f74fd64b81165811c9c6'),
    '@CUserGame@SetWheels$qs': (
        {37: 38},
        '40a27c217f06362f81d2f2c61f4e9e3639d2eaeb0a14f3ba43db432a6fc1255c',
        '4de2f2589e5d134c266f9289f37fda50c22714e1904185f887f12481db1993ce'),
    '@CUserGame@SetAxles$qs': (
        {37: 38},
        '62b9392db2e950ab4e44f2be840c4360602390b81479ba26009b00cc6e7df296',
        '8d4cb412cc84ef993476c1d9af58f13f78b7d35cb3809abc4754d2c8f1776a78'),
    '@CUserGame@SetTongues$qs': (
        {37: 38},
        '9fcbd73035dffdf97ae3c9fdea7e2f5138fa3782ea286a3d49ba19c4ef34e938',
        '129f428ca5c644e71db05c251aeb02c32672bd36c0be206c30c710d05a4f0b44'),
    '@CUserGame@GetMoney$qv': (
        {},
        'bffe547209545dc8887a2d352fac1f1f0bb9c8d599e381a390a0626ac5962d72',
        '7d7d614396a17330756818bbdd959e70ce411534bfa93de1bebcb67c206f8979'),
    # Both resource loaders pass a constant type to FindResource. BC5
    # uses a single doubleword push where the CD uses two word pushes.
    '@CRandomEvent@$bctr$qs': (
        {70: 69, 93: 92, 101: 100, 127: 126, 136: 135},
        'e534bac0f4aba98644bd0564ab5759092d005cf4f1086024f9bbd2ed2b0c45d6',
        'd5b56cf4eead4acd45a3fa96610aebfa94e1b90d866aad35e49a601daf6313c3'),
    '@CLandmark@InitData$qs': (
        {42: 41, 65: 64, 73: 72, 101: 100, 110: 109},
        '52cbe421272215db901636bcc839d0ebb0bc5e0efe5283d3e0e230986e8a5761',
        '9c79e4cb89b7afe99cbe9fc7db5867db30342391082047f55df990223dc82f45'),
    '@CLandmark@JounalEntry$qv': (
        {106: 101},
        'f0e8e9e74d6a5d536576d04ab972066bda9296497709ba93af6e3f1f734bb798',
        '5dafc4abe4ccf2efc0f9cf1f2a231d1824774583a2662f33f7c47f611bd74e2a'),
    '@CLandmark@GetAnimalFreq$qv': (
        {},
        '4927841051702ef4500c7c3af6b060afe7eb57870a961433248827a9b18260d6',
        '17cb0ec11beed24b93515428dea7639edb3960fa5f9294649db3aa9aa3268063'),
    '@CLandmark@GetTalkerNameID$qs': (
        {},
        'f9ee4a386b2285ff6241ce25b20b473da2c2208883cc5a82ac37e07288f4e961',
        '3a93f6d044a12e2091e6203a0c224fa477367cb00de6a36b992ff81b795ca165'),
    '@CLandmark@GetTalkerTextID$qs': (
        {},
        '46dee6ed5bbdf33c8a37a572ada8f14c27a75563df8f17a3b508a88d242af6a4',
        'a6324a48e9dc6a958e5f538650a599b3a08236dfd6ad61740fc77797cc89a25d'),
    '@CLandmark@GetTalkerWaveID$qs': (
        {},
        'c2de08b89a34a629bba0ab3b24213434fcf0a392c4807cc91eda8169a0b6e92b',
        '2c2561415e7a5577b1149bea08c00b337fb8864c12c06df007f9fcf7fb041afd'),
    '@CLandmark@GetRiverWidth$qv': (
        {},
        'b293d305b2e70f43b2ba6ad375bd29e8d72edb3807d6595dd64d08a40b5db91a',
        'd84b563e0b1a3a31ac022a60fe6a6202c81de517ddd114f787938b23f4ee8ef0'),
    '@CLandmark@GetRiverDepth$qv': (
        {},
        '1e7d3ca330599889a047271880f11fc353725950ffa75a4204d8e8f7801f7eda',
        'eac9e3778110596623cb67fc6223606c266c0c68027ab08f968bb4cee0310d15'),
    # BC5 tests both words of the constructor pointer and emits a single
    # branch after allocation. GetPixel shares the other error return, tests
    # AL instead of AX and accumulates the row offset in DX.
    '@Image@$bctr$quiuiuiui': (
        {29: 28},
        '5081d76ed691dcf12e570d770ac85423f8c2d83405671bb7c97592305f69d843',
        'cdfc8aacd4ec0486e3b3f176da2819677791d4ef4ecc9d4304e8103e0ad70865'),
    '@AnimationObject@$bctr$qv': (
        {21: 20},
        '7c4caec4c42bc70c9b55a823cfd3d3286640ac95745793d7f7f61fa8eb50c03b',
        'bd391e693dbe52d977e65c4f4c72e67cb559daa2b5a8995bef58dfb6fbdb9b2d'),
    '@AnimationObject@GetPixel$qii': (
        {196: 197},
        '86d82b80cd79f39952f71ee29896cb0408e974a1369de359791191b9849c87cf',
        '26120a6438e72baf2460b961734f1eaf33817fa155aff97dd868bd766ac03167'),
    # BC5 compiles both scanline loops from C++. Only the two huge-pointer
    # imports need their loader offsets translated. The two GetImagePtr calls
    # use their actual BC5 call sites.
    CLEAR_OFFSCREEN: (
        {614: 652, 722: 756},
        'e16103ed80aa2d17edc0b991ee5c4af7039f8cdd040e61e5d4562f9d4d556ebe',
        '8036d07111a8e4a1374547f78b8c0006af492478a57d664fbdb21115e949e34c'),
    COPY_OBJECT: (
        {},
        '79e7019eff62dd3cc46d65b833af72f5b84035820a5a3b83cc841d0eebba3b89',
        'de768a4692d23bd958c4e3173d60cc32e547e09b345768c1ef6f0ccab4a3b110'),
    '@AnimationObject@GetLastTimeDrawn$qv': (
        {},
        '419df6657565ea659015e1bcf4801cc45ddc5c61f9a41ac3d8ad4ce7d0843c33',
        'd5b85cea294aeb05f8b56251f6794708e19a5867f1913e7d2c50627fe40ae9a8'),
    '@CLandmark@GetCost$qss': (
        {},
        '6f0c351d278c040965805f1ba70976d5cf5806d9a9a9e7bf3f6cc956a823fbdb',
        '0d31d183a23b6ab98788a5cd83ba91adb134a413a9fbc34afd86ac03fbfc3111'),
    # The two refusals share the first message call on the CD and the
    # second in BC5. GetTraderText shares the same tail in reverse order.
    '@SETUPTRADE$QSS': (
        {130: 132, 151: 153, 167: 169, 177: 179, 201: 218, 236: 196, 275: 277,
         312: 314, 373: 376, 436: 441, 464: 469, 492: 497, 520: 525, 547: 552,
         574: 579, 601: 606, 628: 633, 720: 726, 742: 748, 758: 764, 773: 779},
        '2d5ee83040b2eefe37c5a877d1b72bc5e280cdc4e0f0125106a59be0ff2f566a',
        '866fbadd89ce7fc7b64669b17c9268c664440390de1f164d7a54e6e9bdc291ef'),
    '@GETTRADERTEXT$QV': (
        {28: 24},
        'cfb8fb6c4001928d6635e0300a15f8def909b92fe3637b3218dd92bfb3275359',
        'd4a2c64c4f2af49b60c28d599bf789ccfb5d017d5f446814652fad90788cf2e9'),
    # AddEntry shares a later failure return in BC5. The constructor
    # pushes far constants as doublewords and keeps the result of
    # GetWindowLong in DX:AX. Both edit callback pairs move four bytes.
    '@LogClass@AddEntry$qnzc': (
        {53: 55, 74: 76, 84: 86, 123: 126, 139: 142, 159: 162, 175: 178, 230: 233, 261: 264,
         285: 288, 296: 299, 312: 315, 373: 374, 410: 411, 434: 435, 453: 454, 468: 469},
        'da897a576e1ea1d305b5b6d23a7213a7a8f7fa824a7cda04076a7c785d0ab97c',
        '7b182b158d98d5bb9652accd25fab030936a765bfed8bd24b523c36121b33d34'),
    '@LogClass@$bctr$quiuiui': (
        {70: 63, 76: 69, 98: 91, 107: 100, 189: 182, 198: 191, 203: 196,
         285: 280, 319: 314, 342: 337, 351: 346, 374: 369, 393: 388, 412: 407,
         432: 427, 445: 440, 457: 461, 460: 464, 467: 471, 491: 495, 494: 498,
         497: 501, 517: 521},
        '88cf16daffc748e6ed7b6f0b2c87d785c204a6d51b5cd7f8e7a77df566f2ddef',
        '56674a637425c0e3f46f5e67d8111ad01682216ac128bba38f9e92e6df5ca4f9'),
    # The CD shares the first call to Display among all 16 cases.
    # BC5 shares the last. Check all 48 table entries independently.
    '@TravelClass@DrawBtnDim$quiui': (
        {253: 52},
        '8ad80dd7d9560026e38d837362cfa175cab4b1b584dc833af198d7ea7e89f915',
        '1bfcbb57c8c7b82fe7fc7f2b6fee496f95d091650f7e8f5495fb75b5a12b44d5'),
    '@TravelClass@DrawBtnDown$quiui': (
        {253: 52},
        'bdb8389dbb034b0ffb7bd8d9203fd5f12579356ae5230ad6cdec73feedfd01f6',
        '52d8e76f6049037d22b980c4a5f2853b153eeced455e20bc108809be5009208f'),
    '@TravelClass@DrawBtnUp$quiui': (
        {253: 52},
        'ab8e37928e1598c0ff8ddcefeffbda46faa276054a9b57bcfaabc15c51640707',
        '5b8640afb824970504e4a9ae95dc2d62add60d7bdad64be95610c4aed4003439'),
    # Three itemState tests use a byte in BC5 and a word on the CD.
    '@DrawBtn$quin17tagDRAWITEMSTRUCTui': (
        {},
        '793f01598243193fb1221bb6a46d9fcf17b4cbb85f32d6ea0b6adc63ef4ecb7a',
        '1bedd2d69c022ead33259f3ee4029ca3fc218f0911c7870bba94f05bd32e9e49'),
    # InitTravelDlg uses a short conditional and near JMP in the CD.
    # The moved records include both halves of the array constructor.
    '@InitTravelDlg$qui': (
        {i: i+1 for i in (*range(226, 1091, 18), 1098, 1101, 1121, 1139, 1157, 1201)},
        'b6a675b832e93693e750f029c5c78cef2792e1aa60caec45164dd26439a58804',
        '2f60c5b81c1426336a6007722bec48ed2117e1f6626555dd8ab841bd7c7667ed'),
    # BC5 tests AL in ToggleItem, omits the redundant pointer conversion
    # in GetPointer and shares later return paths in InitPalette. WinMain
    # saves the result on the stack and calls methods from other objects.
    # Both lifetime methods test 16-bit pointer halves separately.
    '@MainWindow@ToggleItem$qii': (
        {61: 62, 73: 74},
        '696050f75356f4b93df3ff0cc20f717af31231daa9b1b0ffa1031a439f46f3d0',
        '9a889273e9237f3be8a331e1bd0265ec5333646b77e34f292a0d1145b2b708e6'),
    'WINMAIN': (
        {91: 94, 105: 108, 114: 117, 146: 147, 155: 156},
        '714d63dcad990b642db4250e4309200b379cfba896d4c1a67057fbe935f94021',
        'c42d4a1bfed911aea91fd1adf27687293d2515d3fe6581777f37d35be1ebd9f8'),
    '@GetPointer$qui': (
        {},
        'b048b1b423ccf8ad747ce36964204f5169ccdc6b378e61d8ff795d4262af8d52',
        '77f2e2fb898a8b8e072ba227b92cac3c64062f35b578012ea4d42362d7718790'),
    '@MainWindow@InitPalette$qv': (
        {53: 56, 67: 70, 86: 89, 101: 104, 107: 110},
        '082933ff45fa6b279e22d9ecd0d38cc4c82287e44e9a115a1de4795c83a46ef6',
        '40fc476ef432aa58853ffe143eb3e93a5923740a738e9f10938e1ecf0fe8f659'),
    '@MainWindow@$bctr$qv': (
        {27: 26, 441: 437, 508: 504, 516: 512, 534: 530, 545: 541, 561: 557, 569: 565},
        '8801e655debcaab003abcf6718e27e0cebd0c2722ff50100dca7c27d506ac3e4',
        '4d5f10d604f2ed4cab0d0eb6075e360b22d8efdec7c380b37d502f34e25aea56'),
    '@MainWindow@$bdtr$qv': (
        {},
        'f392760c0d4f2862cffe3387eed1860c8523e03598ceef64fc968f70fc46cb03',
        '9563a57e57b71e6a8bf05fe2a2d2c6df402cf1ac2aca5fe54abd9dc3a3af3a80'),
    # Both versions share the depth and payment errors. BC5 puts the
    # common calls at the later sites (192 and 490), the CD at the earlier
    # ones (157 and 331). Match the 29 actual loader records by target.
    '@SETUPRIVERCROSSING$QUIS': (
        {127: 129, 165: 190, 194: 218, 212: 236, 235: 259, 246: 270, 272: 296, 314: 361, 342: 389,
         355: 402, 382: 429, 406: 453, 424: 471, 440: 487, 468: 331, 479: 342, 508: 529, 519: 540,
         544: 569, 564: 589, 586: 611, 644: 669, 655: 680, 683: 709, 694: 720},
        '3a6efdaa9b1cc87d38d1c488c1893d4d33553e95b2e7dfc3b95a5b7ceecc6ad1',
        'd470e7a751cfeacd22e56524a86e62d0daf91f53eefb9e9ca29f2141d83c76b1'),
    # LEGENDS.CPP. The two GetWindowLong callers retain the pointer
    # in DX:AX. InitLegendDlg passes two null pointers as doublewords.
    '@DrawLegendItem$quin17tagDRAWITEMSTRUCT': (
        {50: 59, 68: 79, 104: 116, 111: 123, 118: 130, 140: 154, 149: 163,
         174: 188, 180: 194, 207: 221, 296: 310, 323: 337, 412: 426, 428: 442,
         444: 458, 453: 467, 474: 488, 497: 505},
        'd307f9ef477dd46b5a2987f73fe4c3352771669aae0d511bf5d6bfcd96d2cffa',
        '0b30c34c0211dd6b997fabe356be3d1b4f99276ff9f193c493f4ca02afa1734b'),
    '@InitLegendDlg$qui': (
        {221: 222, 237: 238, 257: 258, 263: 264, 279: 280, 288: 289, 298: 299,
         309: 310, 369: 371, 392: 394},
        'e35282e857cae030e481850c4a4af37cdfa5c9ca164045e086e5e1a47432d4d4',
        'd5bd74e8635050194d5fe39c3f64963976540e049645f8b15da99a82faa1200b'),
    '@LEGENDDLGPROC$QUIUSUSL': (
        {67: 71, 118: 134, 129: 145, 159: 169, 178: 188, 198: 208, 218: 229, 239: 250, 272: 283},
        '6b974104029c3282d4e4d2321349ceaf25bb150e58f985202184e1dd5e5f6ef0',
        '61877199f30e590c7990e132f5e8d800a193673f208da51aafdeb171a9c481b2'),
    '@CLandmark@GetRiverDifficulty$qv': (
        {}, 'b8a25096648d13e620eaa1258a2ebc428d2686cc73e2bdafe3cfad169c20d937',
        '396d9c952693b1a42b4e63f8c911d84e1f7b2d9b42962d7ad1ee1d7a85fa8c83'),
    HUNT_RESULTS_PROC: (
        {}, '3deba0b2433301060e3c4b258847b3f524e6a61fa5499300eeb0bd5e38106799',
        '4a3e8e49d4876676dffa37a0f03f761182b583e053fd24aca5412f09ee54e5be'),
    # TRADE.CPP. Use the instruction spans below only for locating
    # original NE records. Local calls retain the offsets from BC5.
    TRADE_DUDE: (
        {}, '76d4ffe23d732c36c63a329f8dbf221fd89e7e91881c3f868105a2963d9f6085',
        '2085f78ab27b6dc3b906e97ab497541028f9af63ab9a4ac5e1cb72dc8eafe0a7'),
    TRADE_PROC: (
        {}, 'f3689f99bceff48381340590525b629821ee1115553f3d4eb08b1bbe1b9a031b',
        '22be12e80bda454e2ec3bb6966965de8866c020d674e3210ced674f062ef7c90'),
    TRADE_INIT: (
        {}, '08cded22df506275c2bbaa39b9ded53d74c2ca977b8ccb23959fea0b9436b326',
        'bb173a8923d207f09dc0c3daab6af5ad696fc38ae5603e7dbd54b9bf8de87971'),
    TRADE_HANDLE: (
        {}, '3a4af9082efd49edf09d7c176a8ba57660940b0c98ee35f992526ba1a871c24c',
        'c4d8eed6055a8ff41483cbb1742557961c7f3b7d78c69c3c98c1c5b6493219db'),
    # BC5 shares SetCursor and the two dialog APIs at different call sites.
    # Map these three independently. Other sites follow instruction spans.
    LOCAL_WND_PROC: (
        {765: 752, 1347: 1583, 1448: 1672},
        '9a2d067590c57bc8dcaddbeea5786cf307b5c6528e2bf54a71ec49995ee11412',
        'bb2bad554e588647bcbdcac67ed75364d5cc35fcbfb04dbc7f6c23f157b12649'),
    # BC5 shares Display at the end of each button switch. The CD shares
    # the first call instead. Resolve the other calls from instruction spans.
    GUIDE_PROC: (
        {2046: 1975, 2207: 2143, 2356: 2289},
        '7340249651a54f3c3bc75250d16677816d54baee7a440b4798f55851dbd92a42',
        '896f314b8b95ee3897f33da454d2e2b9af09ee210b3182ee255cdd07e959e637'),
    GUIDE_INDEX_PROC: (
        {1179: 1175, 1256: 1257, 1322: 1319},
        'a142cb7e99aeeb0d9eb1b6a265b7bf70ca4c536ee5905e785d018bdf3b94a943',
        'c99e68b32d03e208e6871602f33a8affe33950845d9ae91172b3337c7a651c96'),
    # Every WILLVALL loader reference follows its original instruction span.
    WILL_VALL_PROC: (
        {},
        '6abb10f7747f89822936b76f387401b67e624725b8df23addaa6d9f66017b62b',
        '77500f222051f850ca0de38ea2df5171e021cc1c031bb52a7e7e8e57e6399d4e'),
    DEATH_PROC: (
        {1619: 1613, 1720: 1719, 1810: 1805},
        '6c09e695cf28c531d06d12706ea0e0ec4c46614af22ea1d3552c4b9210beef6d',
        '321c61d1060a03ee0f55d5e96fc83d4f541d9ac1c05208596f27372163a8f310'),
    EPITAPH_PROC: (
        {1425: 1427, 1502: 1509, 1568: 1571},
        '3408ada3ad44e00d9ae9b9740b2ece27f6c2f3a8233bb685817b6e8c282241b2',
        'c36072f575039eab917f4588d34859b1c386ec2ba8deba3d61c56d0d1e8ba89c'),
    # The score dialog has 251 loader relocations. Derive their moved
    # sites from the complete instruction spans below.
    SCORE_PROC: (
        {}, '58d4b325124e73c66dbb62564dfc33f2566ed0ad5765b9eec7b3557b9a9de580',
        'cab08c2b70c756f396251774277faeec198714ea1bda807b7e5a2ce976355c3b'),
    SCORE_INIT: (
        {}, '90dcaa1c21158b6b4eeeb7dea5d5caac8d330ce039ca9fa7e1fd2e3e18863d66',
        'e1733370d7280b3402462092bb14508c8fde699bdac93a7c1e316c530cdd0e31'),
    # The party index uses LEA and ADD in BC5. All following calls
    # move back two bytes, including the load of the drowning label.
    '_raftaccident': (
        {353: 355, 367: 369, 393: 395, 409: 411, 432: 434, 446: 448, 460: 462},
        '7efaac29e32836ad12e04679d1c2a8e4e37101dd0eac7af5ba31cba0d9acb303',
        '1e7f499b0d5669a209cca927f719a2d9bc31a3a041131f9bf6ad407d2e7e346e'),
    # BC5 compares the high and low words of the cash balance separately.
    '@CThief@DoEvent$qv': (
        {376: 375, 400: 401, 487: 488, 518: 519, 535: 536, 550: 551, 578: 579},
        'ad61914641941fadbddaedd02710fbf67c2767f43bc5cb3c6a7cc42bd38bd3e3',
        'fc9c2848ee4bc744f292b90eff98ae7abeaf77e870c88d4d19b1d33c59c9d768'),
    '_DaysEvents': (
        {448: 450, 468: 470, 489: 491, 779: 781, 859: 861, 1001: 1002},
        'd252b8c35abe9bb42b4c3b231b65b588245178efe138995f28a6043c3d705ae7',
        '63690e29266444b2045a33e54f369b41fcc0cc3e0ae1cd5dd874833b5e149568'),
    '@CSickPerson@DoEvent$qv': (
        {254: 257, 274: 277, 324: 327, 368: 373, 378: 383, 420: 425,
         506: 511, 522: 527, 537: 542},
        '7214c8ddc998fdece1780423fbf6aeb00e16e5304d7d9a7645c426d1c9d59e83',
        '763bcdea747d49aa7dfd747fee3ec3c6c4d3f777bb3d6b6b07bf1ef2aa90b8cb'),
    # BC5 shortens the temperature and resource ID sums.
    '@CUserGame@InitMonth$qs': (
        {224: 228},
        '308f05f592f9b15f639930c64dec12110dbf82f92fcd090c255e298077d6fbff',
        '61c2d7ea4fe45cf2d282409b09d3addadc24278ba7b44fc3ac69769ee736ce3a'),
    '@CUserGame@InitOccupation$qs': (
        {138: 139},
        'a9ac4fdc6b99d6358202f6411f4b3cacea3efc4699fc87660ce23704be84c54a',
        '818d1082eb1afe5a2b0a2629fd784bd93b141b371b74b6d3179522556bc2cd07'),
    # BC5 uses LEA for the name ID, SI for the postincremented landmark
    # index, extra moves for weather rows and byte tests for wagon flags.
    '@CUserGame@InitNames$qv': (
        {98: 100},
        '89f9842c549e7973de8125859ba1df132664ed8ac93209407500b8bee5b9e45e',
        '86a038c96adf4c3473aa1ec31febbd8c19ab50ccfe9c31ba768bea8f2108533a'),
    '@CUserGame@UpdateLandmark$qs': (
        {144: 143, 160: 159},
        'bb2004b2113aa056eb8cdad51ee07e5f3f4a710f30fd4c9c8684f401038735bd',
        'b661086f65da3989095847dc41d3dfb8c67d70fbd8493bbdf1db70de9de6034b'),
    '@CUserGame@UpdateWeather$qv': (
        {156: 154, 182: 180, 266: 262, 299: 295},
        '0c53daebe550f6599f6376f400e49cd67d687654685965de6235f649b9444d19',
        'd439d34c47e9fc59a6a611830e656022ca6d0f9373da43dc988d9a13043ab289'),
    '@CUserGame@ANewDay$qi': (
        {142: 145, 156: 159, 201: 204},
        '747c7fc647696bbffce9c0da1a0c0b1b9b1a7318b8016f5af7407a82b559ae10',
        'c272e7b3b64e659fa08fac3ad7f130dd68a6819a0713a7b7211e6107ea403011'),
    # Each message dialog resource ID takes two pushes on the CD. BC5
    # emits one longer push, moving the last two loader sites forward.
    '@GetLastDlgLoc$qnzcn7tagRECT': (
        {82: 87, 127: 132, 156: 162, 213: 220, 242: 250, 297: 305, 324: 332, 377: 385, 388: 399,
         399: 410},
        '3c47a7232c17a78e2db7ec7ae2c0f27ff9ee8b65d3f638b0e8169028363b394c',
        '382a2e1ee149fb07c9c874600c0b3d0e06bf125696d299b93cc17054adaedb1d'),
    '@OTMSGBOXPROC$QUIUSUSL': (
        {848: 854, 864: 870, 871: 877, 896: 904, 921: 929, 946: 954,
         971: 979, 992: 1000, 1017: 1025, 1032: 1040, 1045: 1051, 1077: 1093,
         1097: 1113, 1117: 1133, 1137: 1153, 1157: 1173, 1173: 1189, 1187: 1203,
         1209: 1225, 1217: 1233, 1230: 1246, 1251: 1267, 1268: 1284, 1278: 1294,
         1289: 1305, 1306: 1322, 1320: 1336, 1342: 1358, 1353: 1369, 1383: 1399,
         1397: 1413, 1419: 1432, 1443: 1465, 1528: 1531, 1649: 1634, 1721: 1725,
         1778: 1800, 1795: 1816, 1812: 1832},
        '23b083f99db51ad101318da5dd3dbb17d27f1a6dda2534aaba4bd17064d42ed2',
        'a8ee1d936320b00902b9dfe23562508a59eb2c45f471b0d2ac103939552a9624'),
    '@OTMessageBox$quinxzct2ui': (
        {99: 97, 110: 108},
        '8b5f8335afb513ae83d275a5059e4d15e787b21507724a612be8b1bd819f82b0',
        'f5517448faeedd3dfd70e787d8ef42db1a786f444ea1e6ee3221581fdbe3c0fe'),
    '@MapClass@$bdtr$qv': (
        {32: 33, 46: 47, 60: 61, 74: 75, 88: 89, 102: 103, 116: 117, 130: 131,
         154: 155, 173: 174, 193: 194},
        '8d2030527018a4f9fd6095006e94ac960be98486e249e04808a70986bcd16615',
        'b4952fc05f8f2b54a29fc5a7ddc65b44ae4002d3dc1ac4549dcfc3be2217d64a'),
    '@LandmarkDisplay@$bctr$quiuiui': (
        {24: 28, 478: 477, 493: 492, 501: 500},
        'cd29a773087c75e5a6a1ba4dc77f84b79ceaa3c2566b0a4e84f3717a32d6b66a',
        '7f31dc48e270aef84df2ee29b890f011081206c3108c77b09bd20d3c003cd07a'),
    '@MapClass@$bctr$quiui': (
        {221: 224, 284: 287, 309: 311, 315: 317, 352: 354, 385: 386,
         391: 392, 428: 429, 537: 536, 543: 542, 580: 579, 638: 637,
         653: 652},
        '692fd3254859d1ab8aef24a1d011d168cbc28a1fb84319da827b724393608600',
        '0134ab8a4bdd1ebd6af57a0b72c5b161775749c4af661dd5e2fcf5c6f7d5bb02'),
    '@TrottyOxClass@$bctr$quiuiui': (
        {57: 58, 75: 76, 83: 84, 86: 87, 106: 107, 124: 125,
         132: 133, 135: 136, 155: 156, 173: 174, 400: 402, 450: 452,
         547: 549, 682: 684, 828: 830, 897: 899, 947: 949, 997: 999,
         1047: 1049, 1097: 1099, 1147: 1149, 1188: 1191, 1206: 1209, 1225: 1228,
         1263: 1266, 1335: 1333, 1343: 1341},
        '8e2676f18767eb67b72a4164d6b0cd5931ddfd6aa77bf93a65c7d782618d166e',
        '455b4f2c8a65e02178952ffdd6b70b46b3510e88faf935ad6f8e1efa49b97981'),
    '@TrottyOxClass@DisplayRandomEvent$quii': (
        {102: 50, 138: 139, 144: 145, 159: 160, 216: 217},
        'b08c326a77307acd20c8da031e2c4da8f6aac614cf6366f8b4a59e3deb303e8f',
        '5e1f8e20a46a8ca213734a6f0443a74eee1e98478aaa17114019c1909485e22b'),
    '@TrottyOxClass@DisplayWagonCondition$qui': (
        {43: 44, 70: 72, 89: 91, 116: 118, 135: 137, 162: 165, 180: 183,
         207: 211, 225: 229, 252: 257, 270: 275},
        'f97440999a36c33a19d9cd3a35f450cbf52ece28e4c9d6b8441baaf94873d26f',
        'e96dacaf66b44cc3b763b3088e3d31436c95aef80857889077df2853b355e477'),
    '@TrottyOxClass@UpdateColors$qi': (
        {160: 161, 188: 190, 210: 212, 591: 592, 613: 614, 917: 919, 980: 982},
        '7a2ccfd10eefb3467793575613719f05908ede1705d591f707f87bd5af95f859',
        '9a115d2a0f5cf9f7e67cb450fad21d3a73ca20b162aff2c32552bed40111c1bc'),
    # One near JE skips the body in BC5. Both pairs of vector destructor
    # callbacks shift with all nine far calls.
    '@TrottyOxClass@$bdtr$qv': (
        {44: 45, 69: 70, 89: 90, 97: 98, 100: 101, 120: 121, 140: 141,
         148: 149, 151: 152, 171: 172, 191: 192, 211: 212, 231: 232},
        '20c3e608dba3c30078bf421fa8509a0a84f400bc98acd60afd4d4dff5c0c2c43',
        '1e1834d143dfbe46de5fb72e47ce11521c7705c62d2aaed45bb9bb50e95c6baf'),
    '@TrottyOxClass@SetLandmark$quiui': (
        {},
        'dd8c7d7860f013429cb37b7ee589ac6402bb9f43474b859c8d01ffc061c1b763',
        '2118b10e95c705628dcc355ee7e6a8d0ce2c541037a464d2a9b6ba41d4194d2b'),
    '@TrottyOxClass@UpdateLandmark$quli': (
        {68: 70, 93: 95, 112: 114},
        'fe879c8e0d853f4040600726be89250b3b6881019649a95dcd87debe307408d5',
        '34cd702ea5385a4b623bf7bbb76f756fdf7cd33de4b61f7d06820ea887f66a8e'),
    # AnimateOx tests a byte in BC5 and loads the object pointer only once
    # after the remainder calculation. The three bitmap draws move back.
    '@TrottyOxClass@AnimateOx$quiul': (
        {112: 119, 194: 201, 311: 318},
        '5de9c8c6a3f43395744e2026ebca5e7ed6dcd7e9f6005d6bc738fcfd988a2025',
        '8786b65eed8d7872402a9ecce1cf640faf83f1f975eb4c97359b8c1dc1709cc3'),
    # RIVER.CPP. BC5 folds pairs of zero pushes and uses single conditional
    # branches. The loader locations move with them. All three routines are
    # excluded, including SetupAniObject with its different return path.
    '@RiverCrossClass@$bctr$quisi': (
        {163: 164, 198: 199, 316: 317, 335: 336, 367: 369, 389: 392, 498: 502, 708: 713, 900: 907,
         1015: 1023, 1129: 1138, 1243: 1253, 1357: 1368, 1477: 1488, 1517: 1528, 1533: 1544,
         1572: 1583, 1589: 1600, 1613: 1625, 1646: 1658, 1654: 1666},
        'b9dac5be5fe7fb3010db0fb35140fbdcec4620a51d0d60393130cdce5b9faa70',
        '84738561a6325fff35dee6211e4c6bd6d83121f4491dd651fa5a0560a7bdac22'),
    '@RiverCrossClass@$bdtr$qv': (
        {31: 32, 53: 54, 65: 66, 87: 88, 99: 100, 128: 129, 153: 154, 165: 166,
         194: 195, 219: 220, 231: 232, 260: 261, 285: 286, 297: 298, 326: 327,
         351: 352, 363: 364, 393: 394, 418: 419, 430: 431, 442: 443, 454: 455,
         466: 467, 478: 479, 490: 491, 502: 503, 534: 535, 557: 558, 580: 581,
         603: 604, 618: 619, 635: 636},
        'e7f136394916b1558483adebca55bec7132f560b5bd0ec20c05d4a4031094815',
        'b425b897f31c6090b15012c2042df2cbcc26a944e3e36868cb8f87a32fb1df05'),
    RIVER_SETUP: (
        {},
        '81722be6ab0d52f58044b81e60d35a3886456c975e9d53a0b0e70ebd114b01c4',
        'af94b805211db2743a2e0eb6df7833d7faf85a94fa3b11b0a4bb98523975f92a'),
    # The river dispatcher calls these six earlier methods directly. Each
    # uses a shorter tick test in BC5. None contributes bytes to coverage.
    '@RiverCrossClass@MoveDebris$qul': (
        {},
        '9391bb18707817a80bfd3bc97523f13a9e744a4ba5f5947177fa4a7c22aab7e4',
        '500e229f89da2bf052a0097681be72af4aa28aff51ace760a2bbc756feb9233d'),
    '@RiverCrossClass@MoveFerryBreak$qul': (
        {332: 336, 379: 383, 401: 405},
        '4008ff8261ea3b5b0700b2879e59fbbc9aa1387f60a07456be6eeeaeff34a8f3',
        '1d00818c9414e4ae8d662300beb03dd3e32fd65fbf2409c3d285a2369b41ce02'),
    '@RiverCrossClass@MoveFerryOK$qul': (
        {},
        '77a7df8c1f7cd12509b7d3e0b2eea28abee5ba4dff9dc0a3d62804e7aac12da1',
        '20ad19ab97e8768b6dd871cfaafd3856c43e965ab4be9fe2ddae512bccad2693'),
    '@RiverCrossClass@MoveFloatOK$qul': (
        {},
        '77a7df8c1f7cd12509b7d3e0b2eea28abee5ba4dff9dc0a3d62804e7aac12da1',
        '20ad19ab97e8768b6dd871cfaafd3856c43e965ab4be9fe2ddae512bccad2693'),
    '@RiverCrossClass@MoveFloatTip$qul': (
        {},
        '36552ce689217f5aff7849f2cae676443524ae07b5a855e1a3d79920dddfaf9e',
        'af8a5c579a8bda05320bfde10c693e1feb08878f0d21ff74666c826ff48eec64'),
    '@RiverCrossClass@MoveFordOK$qul': (
        {146: 154, 170: 178, 191: 199, 218: 230, 241: 253, 262: 274},
        '7bd60894de145232209c5da9a51845b10e31592ff1d188ea5409392cb0b9fa45',
        'c6df735ed8bd7c00ca30afd5e496515f49fb851504b47a6dfffd06dcd861b50e'),
    '@TravelClass@CheckContinue$qui': (
        {57: 58, 77: 78, 116: 117, 135: 136, 160: 162, 178: 180,
         203: 206, 221: 224, 246: 250, 264: 268},
        '0ee4231c139d101037345997ab6a29b46ab7e78385f9728ade1685a01cada41f',
        '41ad58e7348d2af64b6052975d5e9606af273e2b7c8b91725a6bd5fb6b2902b5'),
    '@TravelClass@Continue$qui': (
        {175: 176, 196: 197},
        'f2915a735ac208875187728a491117e0bb81ea038acb14e5cc7749e1dc1f9c69',
        '6b05bffe2dc556a82fadf06a944df97e21b1c0d11a677ed656af3b98ceb72968'),
    '@TravelClass@ContinueFromLandmark$qui': (
        {135: 136, 162: 163, 204: 205},
        'd74c1be49a4c2d8c688268da05ec89e8fd757afd9757e54b80bacee9989b8ffd',
        'a233c3de8b43431b1f29cc20414630818f0ccc03484aeda7c3185fc37728d8e0'),
    '@TravelClass@DoRest$qui': (
        {87: 88, 127: 128, 170: 171, 198: 199, 222: 223, 240: 241,
         263: 264, 289: 290, 332: 333, 358: 359},
        '7c6710539247a96cf33672b8997b091f943f9e93fe42d6960a25a519426991ac',
        '1bd4a612dc6ab31e4cd541f7f8a1b07c94b99c80cc91c74c6442841a223a5c7e'),
    '@TravelClass@OnTheTrail$qv': (
        {},
        '2c55b3f46e063d47fcfc3dfd1331b85664138344c2c7856e1efaf817b817df6f',
        '3bea946be0da9cdb7837823cc3506ab9c58ef1034293b3e7ed05675c78b2833e'),
    '@TravelClass@Update$qui': (
        {265: 266, 285: 287, 467: 470},
        'cf7141c6e244db4072bf05d9070555f22664c8d550ce7bc4d5aabd3dc4476656',
        '4ebf81b4271275f78626ff97e04914dfd66276dc2b7fb1ceef8a95a8dbf0d59c'),
    '@RaisedPanel@LoadRes$quiui': (
        {38: 43, 44: 49, 152: 150},
        'd9dc081fad20a8f494db36f49cc964bbb6a52c1304aff1afa129d128f77a4cbe',
        '0d7e8584cffe20ac7d89d2ebd0f43440f1be25c5a067d5a131f4213a496f57e4'),
    '@DIBObj@Display$quiii': (
        {169: 170, 253: 254, 342: 343},
        '257a90b7c190bb7e2f9e0926fbcdaa6194fb182895df29988a8f54a58d2c1e2e',
        '5c031673030214a34a2891a5fc218cef7841f9c529c0005bfecfee4e2f550748'),
    '@DIBObj@LoadDIB$quiuiiiii': (
        {},
        'cfaa31a73de6c3d82e5b3e0d7443400d49cadb0197fe599a8efa93d11a06b7e0',
        '8ab472107320393996069b08f2164d4700b4e2453fc55c8d12d36cf4610ce998'),
    '@DIBObj@LoadRes$quiui': (
        {39: 42, 45: 48, 62: 65, 256: 258, 264: 266},
        '3c1224c4dd6a40397ca36022a5f39451597eefbb0a76509669032bfbf9f380b9',
        '7bb23d33e1628b137e24560e6680ab7b991bc905b6ac25537d086bdf528e4280'),
    '@TravelClass@DisplayWeather$qui': (
        {i: i+3 for i in (52, 121, 129, 138, 148, 159, 176, 196, 215, 231, 262, 271, 280, 289)},
        '8a6c4f4f5b81e85b479ec5062ccd3215d2b35506d79880c30af5216cf521dd1a',
        '70019e5d02da87123ce616895536f8bd259ef081de1cd7b44a50933771526aa1'),
    '@TravelClass@UpdateConditions$qui': (
        {1239: 1240, 1249: 1250, 1265: 1266, 1281: 1283, 1291: 1293, 1323: 1325,
         1333: 1335, 1348: 1350, 1364: 1367, 1374: 1377, 1396: 1399, 1412: 1415,
         1422: 1425, 1433: 1436, 1443: 1446, 1452: 1455, 1473: 1476},
        '8532e7f5efc06dea2418b2e9f4972279f66b5547c42aa32e481f48d184d43719',
        '3898925272dcb64bb5df610212915c968845ca747ea34d723882cf5e55283ff0'),
    '@TravelClass@EstimateDistance$qnit1': (
        {},
        'e6d60dcc0378c14c09bec40fc7f5f6b09cda7ef7637e9adcb3e4fb828c97797e',
        'cabe1225a5871b94567b5d249c3d95c2a5875750563c15797bfbb6b1fc740a87'),
    # In both setup dialogs the 386 target emits a near JZ on allocation
    # failure. The CD uses a short JNZ over a near JMP.
    '@InitWelcomeDlg$qui': (
        {i: i+1 for i in (324, 342, 360, 378, 396, 414, 432, 450, 468, 504,
                          520, 527, 555, 580, 605, 630, 655, 680, 705, 730,
                          755, 770, 779, 785, 800)},
        'e13e52d471d56f1cc3961b62f5a915d0b4930db080dbba73bd21111bde8efca4',
        '27e1c54e02ccdb245b07e7bfabc2d5d6318baf73b8e00dd5099e12ad3c391e70'),
    '@InitStartDateDlg$qui': (
        {i: i+1 for i in (393, 411, 429, 447, 465, 483, 501, 519, 537, 555,
                          573, 591, 609, 627, 645, 663, 681, 699, 717, 753,
                          769, 776, 804, 829, 854, 879, 904, 929, 954, 979,
                          1004, 1029, 1054, 1079, 1104, 1129, 1154, 1179,
                          1204, 1229, 1254, 1269)},
        '9c290ab2b7aed269a2a6a5a2092c776b9ad1cd81fb827a3c1827ad6ddbf1e813',
        'bfb603dbda49572e6652f80e5cf9299d0d14b020ff82c2c4d827ebedc0904e77'),
    '@InitPartyStatusDlg$qui': (
        {i: i+6 for i in (378, 394, 401, 421, 446, 461, 470, 476, 491)},
        'd498f2818282a962459b9be199be1cd9bcae70407135a537f601cf6d57be3e4d',
        '57175a566a94a62f2a98c06b070263cd03a5ae036e7d0620600512053236fd7b'),
    '@UpdatePartyStatusDlg$qui': (
        {2239: 2240, 2256: 2257, 2271: 2272, 2288: 2289, 2302: 2304,
         2313: 2315, 2327: 2329, 2364: 2366, 2375: 2378, 2394: 2398,
         2404: 2408, 2415: 2420, 2425: 2430, 2447: 2453, 2467: 2473,
         2486: 2492, 2495: 2501, 2506: 2512, 2520: 2526, 2559: 2565,
         2568: 2574, 2579: 2585},
        '5bfffd14d282fa8d5a58d8a9a0cec40c5e33c6cecb8afe2caedc659735b05a7d',
        '864dd124b72203850ce39abf301ba1e2273942bb2e3ce9021e04c1fadf6984c3'),
    '@TravelClass@UpdateTicCounts$qv': (
        {106: 110, 149: 153, 230: 234, 267: 271},
        'f7d7f23c53244f2aed55ad8b97086955639a82a3aa95f7a7e880e89317b75e92',
        '6cfc1eb1efdfa32bf9bb304a7a1fe4ff088b66e520e694d669177a4b3da943b9'),
    '@CSupplyList@TakeFromWagon$qv': (
        {816: 818},
        'a10124aea1a85ae8305f0df1c70aeeb7859ccce4b118f0313bf76f10414b5807',
        'b2d94c1fe3e5d435883da7e445fb00d599d1bd8e97b54a7d03a1144f99796230'),
    '@CUserMessage@UpdatePronouns$qs': (
        {97: 98, 123: 125, 140: 142, 166: 169, 192: 196, 218: 223, 244: 250,
         270: 277, 296: 304, 313: 321, 333: 341},
        '96753b6e966084b5016f953a4595c33bdedfe4fdb91db9b888a7e9c758fdd5fe',
        '9d6870d8aa9d87603952d032a36727e951a20bb3052c3e7c414c45e54243c36f'),
    '@LoseSupplies$qsn11CSupplyList': (
        {356: 358, 373: 375},
        'd760e4428c1f60334fb685b37353122ac636c6526c747002043d017bbc7fd1bd',
        '139f11ab783f89366f7ebf9c44b3d20e6a6ab0339837c0681433e7d522bd5bca'),
    '@LosePeople$qsn11CSupplyList': (
        {78: 80, 125: 127},
        'fe58d73663f4cb4b1698de35790b746789a2c59a5873ffdc09f200cf62f87c47',
        '222d7aa251add44967030a2f252eaa362c21a430ec4d151b447d6c9825313eed'),
}

UNCREDITED = WORK_IN_PROGRESS.keys() | RESIZED_WIP.keys()


# Original offset and the two lengths of each differing instruction sequence.
# The status dialog includes two changed jumps and two changed call
# displacements in addition to the shorter comparisons and index calculations.
INSTRUCTION_SPANS = {
    # Both loops double the supply index with ADD. LEA handles the negative
    # displacement of the first person slot, shortening each loop by two bytes.
    '@LoseSupplies$qsn11CSupplyList': (
        (334, 2, 2), (338, 2, 2), (349, 7, 5), (366, 2, 2)),
    '@LosePeople$qsn11CSupplyList': (
        (42, 2, 2), (63, 7, 5), (94, 2, 2), (116, 2, 2)),
    ABOUT_PROC: (
        (30, 3, 3), (46, 3, 3), (147, 6, 3), (159, 4, 3), (189, 4, 3), (248, 9, 9), (319, 3, 3),
        (343, 3, 3), (361, 3, 3), (380, 3, 3), (398, 3, 3), (761, 9, 9), (852, 4, 3), (960, 4, 3),
        (976, 4, 3), (1001, 2, 2), (1035, 8, 2), (1091, 3, 3), (1182, 3, 6), (1193, 9, 0),
        (1267, 3, 3), (1300, 3, 3), (1342, 4, 3), (1358, 4, 3), (1367, 3, 3), (1374, 5, 4),
        (1566, 3, 3), (1608, 3, 3), (1624, 2, 2), (1638, 1, 0), (1640, 3, 3), (1646, 2, 2),
        (1650, 1, 0), (1652, 3, 3), (1672, 3, 3), (1678, 2, 2), (1714, 4, 3), (1783, 3, 3),
        (1836, 3, 3), (1907, 3, 3), (1930, 4, 3), (2006, 4, 3), (2099, 3, 6), (2118, 9, 0),
        (2180, 3, 3), (2219, 2, 2), (2224, 6, 5), (2312, 3, 3), (2436, 3, 3), (2441, 3, 2)),
    ABOUT_RANDOM: (
        (15, 4, 2),),
    '@Rafting@$bctr$qv': (
        (20, 2, 2), (38, 5, 4), (77, 4, 3), (151, 9, 9), (209, 9, 9),
        (542, 6, 5), (578, 6, 5), (606, 9, 8), (638, 4, 3), (653, 8, 6),
        (669, 7, 6), (689, 6, 4), (716, 2, 2), (793, 2, 2), (823, 2, 2),
        (897, 2, 2), (935, 2, 2), (1180, 5, 4)),
    '@Rafting@$bdtr$qv': (
        (20, 9, 7), (70, 2, 2), (87, 2, 2)),
    '@Rafting@MoveLittleRaft$qui': (
        (106, 7, 5), (155, 2, 2), (332, 2, 2), (337, 6, 6)),
    '@Rafting@AddRock$qv': (
        (39, 2, 2), (53, 4, 2), (74, 3, 3), (135, 5, 4)),
    '@Rafting@MoveRocks$qui': (
        (10, 3, 3), (28, 3, 3), (45, 3, 3), (65, 3, 3), (98, 3, 3),
        (178, 3, 3), (279, 3, 3), (350, 3, 3), (421, 3, 3), (492, 3, 3),
        (564, 2, 2), (586, 2, 12), (607, 25, 3), (679, 3, 3), (713, 3, 3),
        (765, 3, 3), (778, 21, 18), (819, 4, 2), (955, 5, 4), (1227, 3, 3),
        (1251, 3, 3), (1261, 5, 4)),
    '@Rafting@CheckHit$qui': (
        (76, 3, 3), (109, 3, 3), (227, 3, 3), (276, 3, 3), (325, 3, 3),
        (374, 3, 3), (420, 3, 3), (437, 2, 2), (447, 4, 3), (454, 1, 0),
        (460, 8, 6), (507, 3, 3), (521, 2, 2), (535, 4, 3), (568, 5, 4)),
    '@Rafting@RaftMessageLoop$qui': (
        (90, 3, 3), (211, 3, 3), (222, 5, 4), (377, 3, 3), (397, 3, 3),
        (417, 3, 3), (437, 3, 3), (457, 3, 3), (468, 3, 3), (475, 5, 4),
        (517, 4, 3), (549, 5, 4), (862, 9, 7)),
    RAFT_PROC: (
        (30, 3, 3), (46, 3, 3), (61, 5, 6), (84, 3, 3), (90, 3, 3),
        (101, 9, 0), (138, 3, 3), (144, 3, 3), (152, 2, 2), (156, 10, 9),
        (176, 2, 2), (186, 7, 5), (201, 9, 0), (235, 3, 3), (246, 9, 0),
        (271, 3, 3), (282, 9, 0), (318, 4, 3), (329, 3, 3), (340, 9, 0),
        (429, 3, 3), (476, 3, 3), (487, 5, 6), (511, 9, 0), (548, 3, 3),
        (630, 3, 3), (794, 5, 6), (810, 8, 7), (826, 9, 0), (849, 3, 3),
        (918, 9, 5)),
    TALK_PROC: (
        (31, 3, 3), (47, 3, 3), (54, 5, 3), (67, 5, 6), (420, 11, 10),
        (565, 14, 8), (621, 3, 3), (714, 3, 3), (773, 3, 3), (842, 3, 3),
        (1079, 3, 3), (1090, 9, 0), (1138, 5, 4), (1315, 27, 3), (1351, 9, 9),
        (1370, 2, 2), (1380, 7, 6), (1437, 3, 3), (1508, 3, 3), (1519, 5, 6),
        (1589, 9, 0), (1666, 3, 31), (1685, 9, 0), (1747, 3, 3), (1755, 2, 2),
        (1765, 2, 2), (1786, 10, 2), (1836, 14, 21), (1857, 2, 2), (1867, 2, 2),
        (1888, 14, 2), (1919, 2, 2), (1938, 2, 14), (1947, 2, 2), (1957, 2, 2),
        (1978, 10, 2), (2028, 2, 10), (2032, 3, 3), (2043, 9, 0), (2063, 5, 4),
        (2135, 3, 3), (2230, 9, 7)),
    METHOD_PROC: (
        (31, 3, 3), (47, 3, 3), (62, 5, 6), (95, 8, 7), (352, 14, 8),
        (377, 2, 2), (386, 5, 3), (1108, 0, 1), (1127, 1, 0), (1139, 3, 3),
        (1196, 0, 1), (1215, 1, 0), (1227, 3, 3), (1290, 0, 1), (1309, 1, 0),
        (1321, 3, 3), (1468, 3, 5), (1479, 9, 0), (1499, 5, 4), (1800, 27, 3),
        (1836, 9, 9), (1855, 2, 2), (1865, 7, 6), (1922, 3, 2), (1933, 5, 6),
        (2007, 3, 31), (2058, 3, 3), (2077, 9, 0), (2132, 2, 2), (2137, 11, 10),
        (2151, 3, 3), (2191, 14, 2), (2222, 2, 2), (2241, 2, 2), (2260, 2, 2),
        (2279, 2, 2), (2298, 2, 2), (2317, 22, 32), (2342, 3, 3), (2382, 14, 2),
        (2413, 2, 2), (2432, 2, 2), (2451, 2, 2), (2470, 2, 2), (2489, 2, 2),
        (2508, 2, 14), (2519, 3, 3), (2559, 14, 2), (2590, 2, 2), (2609, 2, 2),
        (2628, 2, 2), (2647, 2, 2), (2666, 2, 2), (2685, 2, 14), (2689, 3, 3),
        (2700, 9, 0), (2721, 3, 3), (2755, 10, 2), (2776, 2, 2), (2789, 2, 2),
        (2802, 2, 2), (2815, 2, 5), (2842, 5, 6), (2870, 2, 2), (2886, 12, 13)),
    METHOD_HELP: (
        (30, 3, 3), (46, 3, 3), (61, 5, 6), (93, 8, 8), (127, 14, 8),
        (152, 2, 2), (161, 5, 3), (516, 3, 5), (527, 9, 0), (601, 27, 3),
        (637, 9, 9), (656, 2, 2), (666, 7, 5), (723, 3, 2), (734, 5, 6),
        (806, 3, 31), (857, 3, 3), (876, 9, 0), (938, 3, 3), (977, 11, 10),
        (1070, 2, 3), (1091, 9, 6)),
    ROUTE_PROC: (
        (30, 3, 3), (46, 3, 3), (61, 5, 6), (302, 5, 5), (376, 14, 8),
        (702, 3, 3), (713, 9, 0), (831, 27, 3), (867, 9, 9), (886, 2, 2),
        (896, 7, 6), (953, 3, 3), (1004, 3, 3), (1015, 5, 6), (1087, 3, 31),
        (1106, 9, 0), (1168, 3, 3), (1225, 11, 10), (1350, 3, 3), (1361, 9, 0),
        (1381, 2, 2), (1386, 5, 4), (1559, 9, 6)),
    STATUS_PROC: (
        (30, 3, 3), (46, 3, 3), (61, 5, 6), (84, 3, 3), (91, 3, 3),
        (97, 3, 3), (108, 9, 0), (216, 27, 3), (252, 9, 9), (271, 2, 2),
        (281, 7, 6), (338, 3, 2), (349, 5, 6), (421, 3, 31), (545, 3, 3),
        (564, 9, 0), (626, 2, 2), (659, 2, 2), (664, 6, 5), (742, 2, 3),
        (747, 3, 3), (751, 2, 3), (770, 9, 6)),
    REST_PROC: (
        (30, 3, 3), (46, 3, 3), (61, 5, 6), (405, 8, 8), (475, 14, 8),
        (500, 2, 2), (531, 5, 3), (671, 3, 5), (712, 9, 0), (854, 27, 3),
        (890, 9, 9), (909, 2, 2), (919, 7, 6), (976, 3, 2), (987, 5, 6),
        (1059, 3, 31), (1118, 2, 2), (1123, 5, 3), (1131, 3, 3), (1150, 9, 0),
        (1212, 3, 3), (1283, 12, 11), (1441, 2, 3), (1451, 9, 0), (1566, 9, 6)),
    RATIONS_PROC: CHANGE_INSTRUCTIONS,
    PACE_PROC: CHANGE_INSTRUCTIONS,
    EVENT_PROC: (
        (30, 3, 3), (46, 3, 3), (53, 5, 2), (66, 5, 6), (85, 3, 3),
        (89, 2, 5), (99, 9, 0), (119, 5, 4), (358, 4, 5), (364, 2, 0),
        (424, 27, 3), (460, 9, 9), (479, 2, 2), (489, 7, 6), (546, 3, 3),
        (617, 3, 3), (628, 5, 6), (647, 3, 3), (651, 3, 31), (670, 9, 0),
        (732, 3, 3), (741, 3, 3), (780, 10, 2), (849, 5, 13), (857, 6, 5),
        (871, 3, 3), (910, 14, 2), (941, 2, 2), (960, 2, 2), (979, 2, 14),
        (989, 3, 3), (1028, 10, 2), (1097, 2, 10), (1101, 3, 3), (1110, 3, 3),
        (1126, 3, 3), (1139, 0, 8), (1147, 10, 2), (1197, 2, 2), (1224, 5, 6),
        (1260, 11, 8)),
    INIT_EVENT: (
        (342, 5, 4), (759, 5, 4), (922, 8, 2), (1262, 5, 4), (1398, 2, 2), (1405, 2, 2),
        (1412, 6, 5), (1439, 4, 3)),
    PAINT_EVENT: (
        (68, 9, 0), (111, 5, 4), (151, 0, 1), (168, 1, 0), (180, 3, 3),
        (204, 0, 1), (221, 1, 0), (233, 3, 3)),
    '@DROPDLGPROC$QUIUSUSL': (
        (30, 3, 3), (46, 3, 3), (61, 5, 6), (86, 3, 3), (94, 3, 3),
        (105, 9, 0), (247, 27, 3), (283, 9, 9), (302, 2, 2), (312, 7, 6),
        (369, 3, 2), (380, 5, 6), (452, 3, 31), (514, 2, 2), (585, 5, 3),
        (593, 3, 3), (612, 9, 0), (674, 3, 3), (745, 3, 3), (751, 6, 5),
        (903, 3, 3), (914, 9, 0), (962, 3, 3), (1060, 9, 6)),
    '@InitDropDlg$quin8DropInfo': (
        (1488, 2, 2), (1558, 8, 2)),
    '@GetDropChoice$quin8DropInfo': (
        (113, 12, 11), (149, 3, 3), (233, 3, 3), (346, 3, 3), (421, 3, 3),
        (496, 3, 3), (571, 3, 3)),
    INTRO_PROC: (
        (30, 3, 3), (46, 3, 3), (61, 5, 6), (158, 3, 3), (174, 3, 3), (210, 3, 3), (234, 3, 3),
        (258, 3, 3), (272, 3, 3), (389, 9, 9), (480, 2, 2), (586, 8, 2), (611, 2, 2), (642, 5, 3),
        (835, 3, 5), (846, 9, 0), (866, 5, 4), (1003, 3, 3), (1056, 3, 3), (1127, 3, 3),
        (1194, 5, 6), (1210, 3, 6), (1229, 9, 0), (1291, 3, 3), (1299, 2, 2), (1309, 2, 2),
        (1330, 10, 2), (1380, 5, 13), (1388, 6, 5), (1401, 2, 2), (1411, 2, 2), (1432, 14, 2),
        (1463, 2, 2), (1482, 2, 14), (1491, 2, 2), (1501, 2, 2), (1522, 10, 2), (1572, 2, 8),
        (1576, 3, 5), (1584, 5, 4), (1592, 2, 2), (1597, 8, 5), (1613, 5, 6), (1668, 0, 66),
        (1698, 4, 3), (1775, 5, 6), (1791, 68, 2), (1869, 9, 6)),
    START_DATE_PROC: (
        (30, 3, 3), (46, 3, 3), (61, 5, 6), (84, 3, 3), (98, 3, 3), (109, 9, 0), (129, 5, 4),
        (538, 3, 3), (546, 2, 2), (550, 5, 6), (560, 4, 2), (574, 2, 2), (590, 8, 6), (610, 6, 6),
        (624, 5, 6), (693, 9, 0), (752, 5, 6), (768, 3, 5), (819, 3, 3), (838, 9, 0), (893, 2, 2),
        (898, 8, 7), (912, 3, 3), (928, 3, 3), (952, 11, 3), (1118, 6, 13), (1127, 11, 9),
        (1144, 3, 3), (1160, 3, 3), (1184, 15, 3), (1216, 2, 3), (1235, 2, 2), (1254, 2, 2),
        (1273, 2, 2), (1292, 2, 2), (1311, 3, 2), (1331, 3, 2), (1351, 6, 17), (1363, 3, 3),
        (1379, 3, 3), (1403, 11, 3), (1569, 3, 8), (1574, 3, 5), (1583, 3, 3), (1717, 3, 3),
        (1739, 8, 6)),
    WELCOME_PROC: (
        (30, 3, 3), (46, 3, 3), (66, 3, 3), (81, 3, 3), (98, 9, 0), (118, 5, 4), (327, 3, 3),
        (335, 2, 2), (339, 10, 9), (359, 2, 2), (369, 11, 9), (388, 5, 6), (412, 9, 0), (533, 5, 6),
        (549, 3, 6), (600, 3, 3), (619, 9, 0), (681, 3, 3), (695, 7, 7), (719, 10, 2), (788, 5, 13),
        (796, 6, 5), (815, 7, 7), (839, 14, 2), (870, 2, 2), (889, 2, 2), (908, 2, 14), (923, 7, 7),
        (947, 10, 2), (1016, 2, 8), (1020, 2, 5), (1033, 7, 7), (1127, 2, 3), (1148, 9, 6)),
    STORE_PROC: (
        (30, 3, 3), (46, 3, 3), (61, 5, 6), (87, 3, 3), (106, 4, 3), (125, 6, 3), (173, 9, 0),
        (193, 5, 4), (372, 6, 6), (383, 2, 2), (387, 5, 6), (397, 11, 2), (418, 2, 2), (428, 7, 12),
        (495, 2, 2), (572, 5, 3), (580, 3, 3), (591, 5, 6), (660, 9, 0), (741, 5, 6), (757, 3, 5),
        (776, 9, 0), (838, 3, 3), (846, 2, 2), (856, 2, 2), (877, 10, 2), (927, 5, 13), (935, 6, 5),
        (948, 2, 2), (958, 2, 2), (979, 14, 2), (1010, 2, 2), (1029, 2, 14), (1038, 2, 2),
        (1048, 2, 2), (1069, 10, 2), (1119, 2, 8), (1123, 3, 5), (1132, 3, 3), (1148, 3, 3),
        (1178, 3, 3), (1196, 3, 3), (1205, 3, 3), (1253, 3, 3), (1319, 3, 3), (1348, 5, 6),
        (1376, 5, 6), (1411, 8, 8)),
    STORE_INFO: (
        (61, 5, 4), (330, 3, 3), (337, 5, 4), (539, 5, 4), (851, 5, 4), (1159, 5, 4), (1467, 5, 4),
        (1775, 5, 4), (2084, 5, 4), (2356, 5, 4), (2455, 4, 2), (2682, 5, 4)),
    STORE_EXPLAIN: (
        (30, 3, 3), (46, 3, 3), (61, 5, 6), (433, 2, 2), (539, 8, 2), (564, 2, 2), (595, 5, 3),
        (795, 3, 3), (806, 9, 0), (826, 5, 4), (982, 3, 3), (990, 2, 2), (994, 9, 8), (1013, 2, 2),
        (1025, 5, 3), (1038, 5, 6), (1115, 5, 6), (1131, 3, 6), (1182, 3, 3), (1201, 9, 0),
        (1261, 5, 5), (1301, 2, 2), (1307, 2, 2), (1326, 10, 2), (1371, 3, 3), (1377, 6, 5),
        (1595, 2, 3), (1671, 2, 3), (1685, 2, 3), (1706, 9, 7)),
    # BC5 converts GetWindowLong results directly to far pointers and
    # uses LEA for the control IDs. Keep the resulting branches and calls.
    TITLE_PROC: (
        (36, 3, 3), (52, 3, 3), (100, 3, 3), (117, 9, 0), (170, 5, 4), (307, 3, 2),
        (315, 2, 2), (319, 9, 8), (338, 2, 2), (348, 10, 7), (366, 5, 6), (390, 9, 0),
        (414, 3, 3), (428, 5, 6), (444, 3, 6), (477, 3, 2), (541, 3, 3), (560, 9, 0),
        (622, 3, 3), (679, 2, 2), (684, 6, 5), (804, 3, 3), (815, 9, 0), (834, 2, 2),
        (864, 3, 3), (870, 8, 6), (886, 9, 0), (910, 3, 3), (916, 3, 3), (927, 9, 0),
        (999, 3, 3), (1042, 3, 3), (1064, 3, 3), (1118, 3, 3), (1129, 9, 0), (1184, 2, 3),
        (1194, 9, 0), (1290, 4, 3), (1307, 9, 6)),
    TITLE_LEGENDS: (
        (38, 2, 2), (57, 3, 3), (112, 5, 4), (143, 2, 2), (153, 2, 2), (156, 5, 4),
        (181, 2, 2), (185, 3, 3), (331, 5, 4), (362, 5, 4), (375, 2, 2), (378, 5, 4),
        (403, 2, 2), (407, 2, 2), (410, 5, 4), (454, 2, 2), (464, 2, 2), (467, 5, 4),
        (492, 2, 2)),
    TITLE_INIT: (
        (35, 5, 4), (236, 3, 3), (601, 4, 3)),
    TITLE_PAINT: (
        (35, 3, 3), (90, 3, 3), (129, 2, 2), (132, 5, 4), (152, 5, 4), (172, 5, 4),
        (198, 2, 2), (247, 3, 3), (258, 3, 3), (300, 2, 2), (303, 5, 4), (323, 5, 4),
        (343, 5, 4), (371, 2, 2)),
    # GetWindowLong already returns the two pointer words in DX:AX.
    # BC5 omits their conversion and pushes a single null constructor pointer.
    '@Hunt@$bctr$qv': (
        (10, 3, 3), (15, 7, 8), (39, 5, 4), (153, 10, 14), (254, 3, 3),
        (286, 10, 14), (299, 9, 12), (352, 6, 5), (796, 3, 3), (808, 3, 3),
        (831, 2, 2), (851, 3, 3), (870, 8, 12), (896, 6, 9), (967, 2, 2),
        (972, 5, 5), (979, 8, 9), (995, 2, 2), (1012, 5, 4), (1019, 3, 3),
        (1024, 2, 2), (1039, 4, 4), (1071, 4, 3), (1088, 4, 4), (1103, 4, 4),
        (1123, 2, 2), (1143, 2, 2), (1146, 2, 2), (1176, 4, 3), (1193, 2, 2),
        (1196, 2, 2), (1209, 2, 2), (1212, 2, 2), (1230, 2, 2), (1251, 2, 2),
        (1269, 5, 4), (1276, 6, 5), (1314, 2, 2)),
    '@Hunt@$bdtr$qv': (
        (15, 10, 10), (82, 4, 4), (102, 4, 4), (122, 2, 2), (125, 2, 2),
        (143, 2, 2), (146, 2, 2)),
    '@Hunt@AddAnimal$qv': (
        (133, 2, 2), (160, 8, 6), (188, 3, 3), (211, 3, 3), (221, 3, 3),
        (237, 2, 2), (264, 2, 2), (300, 2, 2), (327, 2, 2), (359, 2, 2),
        (363, 2, 2), (368, 2, 4), (372, 2, 2), (379, 6, 6), (410, 3, 3),
        (417, 2, 2), (421, 2, 2), (426, 2, 4), (430, 2, 2), (437, 6, 6),
        (509, 2, 2), (514, 2, 2), (562, 2, 2), (593, 2, 2), (598, 2, 4),
        (603, 2, 2), (652, 2, 2), (683, 2, 2), (714, 2, 2), (815, 2, 2)),
    '@Hunt@CheckAnimalBounds$qi': (
        (189, 3, 3), (204, 2, 2), (210, 2, 2), (216, 21, 5), (258, 6, 6),
        (311, 2, 2), (317, 2, 2), (323, 4, 5), (348, 6, 6), (474, 6, 6),
        (500, 6, 6), (567, 3, 3), (591, 6, 6), (658, 3, 3), (682, 6, 6),
        (749, 3, 3), (773, 6, 6), (899, 6, 6), (925, 6, 6), (992, 3, 3),
        (1016, 6, 6), (1153, 6, 6), (1179, 6, 6), (1302, 6, 6), (1328, 6, 6),
        (1451, 6, 6), (1477, 6, 6), (1600, 6, 6), (1626, 6, 6), (1749, 6, 6),
        (1775, 6, 6), (1852, 3, 3), (1876, 6, 6), (1939, 3, 3), (1963, 6, 6),
        (2026, 3, 3), (2050, 6, 6), (2173, 6, 6), (2199, 6, 6), (2322, 6, 6),
        (2348, 6, 6), (2484, 6, 6), (2510, 6, 6), (2632, 6, 6), (2658, 6, 6),
        (2780, 6, 6), (2806, 6, 6), (2928, 6, 6), (2954, 6, 6), (3076, 6, 6),
        (3102, 6, 6), (3165, 3, 3), (3220, 3, 3), (3228, 2, 2), (3251, 7, 20),
        (3261, 3, 2)),
    '@Hunt@CheckWater$qi': (
        (154, 10, 5), (193, 6, 6), (236, 6, 6), (279, 6, 6), (305, 6, 6),
        (348, 6, 6), (391, 6, 6), (434, 6, 6), (477, 6, 6), (503, 6, 6),
        (546, 6, 6), (599, 6, 6), (625, 6, 6), (664, 6, 6), (690, 6, 6),
        (729, 6, 6), (755, 6, 6), (793, 6, 6), (819, 6, 6), (857, 6, 6),
        (883, 6, 6), (936, 6, 6), (975, 6, 6), (1014, 6, 6), (1052, 6, 6),
        (1078, 6, 6), (1116, 6, 6), (1142, 6, 6), (1170, 3, 3), (1195, 6, 6),
        (1221, 6, 6), (1235, 3, 3), (1260, 6, 6), (1286, 6, 6), (1300, 3, 3),
        (1325, 6, 6), (1351, 6, 6), (1364, 3, 3), (1389, 6, 6), (1415, 6, 6),
        (1428, 2, 2), (1435, 2, 2), (1452, 6, 6), (1461, 2, 2), (1478, 6, 6),
        (1487, 2, 2), (1492, 6, 6)),
    '@Hunt@MoveAnimal$qui': (
        (105, 3, 3), (111, 9, 8), (127, 2, 1), (132, 14, 12), (149, 10, 9), (291, 3, 3),
        (299, 8, 6), (329, 7, 3), (339, 4, 6), (365, 3, 3), (371, 15, 13), (388, 7, 7), (417, 3, 3),
        (456, 3, 3), (481, 3, 3), (551, 3, 3), (557, 2, 2), (660, 3, 3), (693, 3, 3), (699, 2, 2),
        (754, 3, 3), (760, 2, 2), (799, 3, 3), (820, 3, 3), (826, 3, 3), (851, 3, 3), (857, 2, 2),
        (913, 3, 3), (1006, 3, 3), (1105, 3, 3), (1113, 2, 2), (1120, 4, 2), (1151, 3, 3),
        (1159, 4, 2), (1424, 3, 3), (1438, 3, 3), (1459, 3, 3), (1739, 3, 3), (2005, 3, 3),
        (2108, 3, 3), (2147, 3, 3), (2172, 3, 3), (2178, 2, 2), (2193, 3, 3), (2207, 2, 2),
        (2212, 7, 10), (2319, 3, 3), (2358, 3, 3), (2383, 3, 3), (2389, 2, 2), (2435, 3, 3),
        (2441, 2, 2), (2478, 3, 3), (2530, 7, 16), (2566, 3, 3), (2599, 3, 3), (2605, 2, 2),
        (2663, 3, 3), (2669, 2, 2), (2711, 3, 3), (2841, 3, 3), (2847, 2, 2), (2902, 3, 3),
        (2917, 3, 3), (2956, 3, 3)),
    '@Hunt@MoveBullet$qui': (
        (109, 3, 3), (117, 8, 6), (147, 7, 3), (157, 4, 6), (183, 3, 3),
        (206, 3, 3), (235, 3, 3), (304, 3, 3), (315, 12, 11), (342, 39, 8),
        (391, 13, 6), (435, 5, 5), (491, 7, 6), (508, 13, 6), (550, 7, 2),
        (568, 3, 3), (574, 0, 14), (582, 3, 3), (588, 2, 23), (642, 3, 3)),
    '@Hunt@FireGun$qv': (
        (87, 3, 3), (98, 2, 2), (105, 6, 5), (136, 3, 3), (176, 3, 3), (226, 3, 3), (239, 3, 3),
        (707, 2, 2), (751, 13, 6), (1006, 2, 2), (1038, 5, 4), (1048, 6, 5), (1098, 4, 0),
        (1105, 6, 10)),
    '@Hunt@CheckHit$qv': (
        (142, 3, 3), (640, 2, 2), (738, 2, 2), (745, 0, 5), (760, 10, 5),
        (937, 2, 2), (978, 2, 2)),
    '@Hunt@HuntMessageLoop$qui': (
        (33, 11, 9), (161, 3, 3), (172, 2, 2), (179, 8, 6), (247, 3, 3),
        (261, 2, 2), (271, 2, 2), (278, 8, 6), (301, 3, 3), (322, 3, 3),
        (343, 3, 3), (357, 5, 4)),
    '@HUNTDLGPROC$QUIUIUIL': (
        (30, 3, 3), (46, 3, 3), (61, 5, 6), (84, 3, 3), (96, 9, 0), (113, 3, 3), (124, 9, 0),
        (169, 3, 3), (175, 7, 9), (197, 9, 0), (221, 3, 2), (232, 9, 0), (256, 3, 2), (273, 8, 6),
        (286, 2, 2), (296, 9, 0), (417, 3, 3), (428, 9, 0), (459, 2, 2), (469, 7, 2), (499, 2, 2),
        (515, 11, 9), (534, 9, 0), (583, 3, 3), (589, 3, 3), (630, 3, 3), (654, 3, 3), (665, 5, 6),
        (689, 9, 0), (721, 3, 3), (796, 3, 3), (819, 5, 6), (835, 3, 3), (846, 9, 0), (866, 2, 2),
        (871, 8, 7), (970, 4, 3), (1103, 3, 3), (1114, 9, 0), (1184, 3, 3), (1241, 2, 2),
        (1246, 6, 5), (1366, 3, 3), (1377, 9, 0), (1403, 3, 3), (1436, 3, 3), (1456, 3, 3),
        (1524, 9, 6)),
    '@PaintHuntDlg$qui': ((26, 9, 0), (134, 4, 3)),
    '@FillStoreFields$quii': (
        (149, 5, 4), (1021, 3, 3), (1028, 5, 4), (1047, 5, 4), (1087, 3, 3), (1128, 3, 3),
        (1165, 3, 3), (1209, 5, 4), (1235, 5, 4)),
    '@InitStoreDlg$quii': (
        (149, 5, 4), (542, 3, 3)),
    '@UpdateStoreTotals$qui': (
        (28, 3, 3), (34, 2, 2), (37, 5, 4), (58, 2, 2), (61, 5, 4), (91, 7, 3), (106, 9, 12),
        (208, 5, 4), (252, 5, 4)),
    WHO_AM_I: (
        (30, 3, 3), (46, 3, 3), (64, 5, 3), (77, 9, 0), (97, 5, 4), (303, 3, 6), (311, 2, 2),
        (315, 5, 6), (325, 11, 2), (346, 2, 2), (356, 10, 14), (404, 2, 2), (427, 5, 3), (435, 3, 3),
        (446, 5, 6), (465, 3, 3), (477, 5, 6), (493, 3, 5), (512, 9, 0), (574, 3, 3), (582, 2, 2),
        (587, 2, 2), (613, 10, 2), (663, 5, 13), (671, 6, 5), (684, 2, 2), (689, 2, 2), (715, 14, 2),
        (746, 2, 2), (765, 2, 14), (774, 2, 2), (779, 2, 2), (805, 10, 2), (855, 2, 8), (859, 3, 5),
        (872, 5, 4), (882, 3, 3), (911, 5, 6), (930, 3, 3), (936, 3, 3), (1034, 3, 3), (1063, 3, 3),
        (1157, 2, 3), (1238, 9, 6)),
    '@GetWhoAmIInfo$qui': (
        (164, 2, 2), (169, 5, 4), (272, 2, 2), (324, 2, 2), (329, 5, 4), (379, 2, 2)),
    '@InitWhoAmIDlg$qui': (
        (168, 2, 2), (176, 5, 4), (195, 2, 2), (199, 2, 2), (207, 5, 4), (226, 2, 2), (284, 2, 2),
         (307, 5, 4), (326, 5, 4), (352, 2, 2), (380, 2, 2), (383, 5, 4), (423, 2, 2), (427, 2,
         2), (430, 5, 4), (459, 2, 2), (478, 5, 2), (605, 8, 2)),
    '@PaintWhoAmIDlg$qui': (
        (66, 9, 0), (248, 8, 6), (284, 8, 6)),
    WHO_AM_I_EXPLAIN: (
        (27, 3, 3), (43, 3, 3), (58, 5, 6), (905, 2, 2), (939, 8, 2), (964, 2, 2), (995, 5, 2),
        (1088, 2, 3), (1098, 9, 0), (1189, 3, 3), (1197, 2, 2), (1201, 10, 9), (1223, 2, 2),
        (1238, 8, 6), (1367, 3, 3), (1378, 5, 6), (1486, 5, 6), (1502, 3, 6), (1521, 9, 0),
        (1583, 2, 2), (1617, 2, 2), (1622, 6, 5), (1702, 2, 3), (1726, 9, 7)),
    # BC5 adds the rectangle origin directly from memory.
    '@CenterX$qm7tagRECT': ((31, 7, 3),),
    '@CenterY$qm7tagRECT': ((32, 8, 4),),
    # The CD shares the first return path in GraveToday.
    '@CGrave@GraveToday$qv': ((39, 3, 3), (165, 2, 2), (167, 3, 4)),
    '@Hunt@AnimalChance$qi': (
        (56, 2, 2), (63, 8, 9), (107, 3, 3), (153, 3, 3), (174, 2, 2),
        (195, 2, 2), (212, 13, 8), (239, 4, 4), (246, 6, 7), (256, 2, 2)),
    '@Hunt@InsertObject$qi': (
        (113, 3, 3), (364, 3, 2)),
    '@Hunt@Background$qv': ((290, 2, 2),),
    '@LoadGame$qui': (
        (201, 5, 4), (230, 5, 4), (273, 7, 5), (398, 2, 2), (453, 4, 3), (472, 3, 4),
         (563, 3, 2)),
    '@GetLogSize$qv': (
        (21, 2, 2), (49, 5, 3)),
    '@SaveGame$qui': (
        (221, 5, 4), (258, 3, 3), (263, 5, 4), (278, 3, 3), (290, 3, 3), (297, 2, 2),
         (313, 9, 6), (325, 3, 3), (360, 6, 5), (586, 3, 2)),
    '@ExportLog$qui': (
        (206, 5, 4), (225, 3, 3), (242, 3, 3), (254, 3, 3), (261, 2, 2), (277, 9, 6),
         (289, 3, 3), (324, 6, 5), (490, 3, 2)),
    '@MainWindow@CheckLogSave$qv': ((15, 2, 2), (66, 4, 4), (76, 0, 2), (82, 2, 2)),
    # The button sites now agree. Return paths and one conditional branch differ.
    SIM_SPEED_PROC: (
        (34, 3, 3), (246, 2, 2), (259, 2, 2), (350, 2, 10), (355, 14, 10)),
    HUNT_TIME_PROC: (
        (24, 2, 2), (29, 8, 7), (207, 2, 2), (220, 2, 3), (262, 6, 3),
        (279, 4, 4), (397, 3, 5), (403, 2, 2), (409, 3, 2)),
    # BC5 doubles each supply index with ADD and folds the name index into LEA.
    '@CSupplyList@FillInSupplies$qnzc': (
        (38, 2, 2), (53, 2, 2), (82, 2, 2), (110, 2, 2), (157, 2, 2), (161, 2, 2), (172, 2, 2),
        (180, 5, 3), (196, 3, 3), (236, 2, 2), (262, 3, 3)),
    # BC5 accumulates in AX and shares the last true return instead of the first.
    '@CSupplyList@CantCarry$qss': (
        (22, 10, 10), (48, 18, 13), (76, 3, 3), (82, 14, 13), (106, 3, 3), (112, 8, 5),
        (122, 4, 4), (136, 3, 3), (142, 7, 5), (151, 4, 4), (165, 3, 3), (171, 7, 5), (180, 4, 4),
        (194, 3, 3), (200, 14, 11), (230, 13, 12), (247, 3, 2)),
    # BC5 shares different tails of the token cases and shifts the final calls.
    FILL_MESSAGE: (
        (51, 3, 3), (257, 3, 3), (280, 3, 3), (296, 3, 3), (346, 3, 3), (360, 12, 11),
        (383, 12, 11), (406, 12, 11), (429, 12, 16), (455, 10, 9), (479, 11, 10), (501, 11, 11),
        (523, 11, 11), (545, 11, 11), (570, 10, 18), (591, 11, 12), (613, 19, 15), (683, 3, 3),
        (757, 3, 3)),
    TRAVEL_CROSSING: (
        (314, 5, 4), (338, 3, 3), (353, 3, 3), (465, 3, 3), (511, 3, 3), (526, 3, 3),
        (616, 3, 3), (624, 5, 4), (632, 5, 4), (641, 5, 4), (654, 5, 6), (709, 4, 3),
        (742, 5, 6), (825, 3, 3), (964, 3, 3), (1046, 3, 2),),
    TRAVEL_DLG: (
        (30, 3, 3), (46, 3, 3), (104, 6, 3), (118, 5, 6), (154, 3, 3), (158, 3, 3), (231, 3, 3),
        (243, 5, 4), (1364, 3, 3), (1372, 2, 2), (1376, 10, 9), (1412, 2, 2), (1424, 2, 2),
        (1434, 11, 9), (1493, 5, 4), (1529, 12, 11), (1792, 4, 4), (1807, 2, 2), (1822, 5, 3),
        (1830, 3, 3), (1841, 5, 6), (1860, 3, 3), (1872, 5, 6), (1888, 3, 6), (1901, 3, 3),
        (1915, 3, 2), (1927, 3, 3), (1955, 3, 3), (1971, 3, 3), (1987, 3, 2), (2004, 3, 3),
        (2010, 3, 2), (2017, 2, 2), (2027, 24, 29), (2053, 3, 3), (2064, 3, 3), (2070, 3, 3),
        (2087, 3, 3), (2107, 5, 4), (2122, 3, 3), (2149, 3, 3), (2165, 3, 3), (2383, 3, 3),
        (2455, 3, 3), (2521, 3, 3), (2527, 3, 3), (2538, 2, 2), (2550, 3, 3), (2562, 4, 3),
        (2590, 3, 3), (2596, 2, 2), (2611, 4, 2), (2625, 3, 3), (2645, 3, 3), (2658, 3, 3),
        (2686, 3, 3), (2691, 3, 2)),
    TRAVEL_COMMAND: (
        (40, 13, 9), (72, 3, 3), (113, 3, 3), (129, 3, 3), (146, 3, 3), (200, 3, 3),
        (206, 3, 3), (219, 3, 3), (236, 3, 3), (290, 3, 3), (296, 3, 3), (322, 3, 3),
        (338, 3, 3), (344, 3, 3), (357, 3, 3), (411, 3, 3), (417, 3, 3), (488, 3, 3),
        (501, 3, 3), (555, 3, 3), (561, 3, 3), (574, 3, 3), (628, 3, 3), (634, 3, 3),
        (647, 3, 3), (701, 3, 3), (707, 3, 3), (720, 3, 3), (774, 3, 3), (780, 3, 3),
        (1321, 3, 3), (1359, 3, 3), (1455, 3, 3), (1474, 5, 9), (1495, 3, 3), (1512, 3, 3),
        (1528, 2, 2), (1571, 2, 2), (1585, 2, 10), (1606, 2, 5), (1634, 3, 6),),
    '@CUserGame@SetOxen$qs': ((17, 6, 5), (53, 3, 3), (74, 3, 3)),
    '@CUserGame@SetWheels$qs': ((17, 6, 5),),
    '@CUserGame@SetAxles$qs': ((17, 6, 5),),
    '@CUserGame@SetTongues$qs': ((17, 6, 5),),
    '@CUserGame@GetMoney$qv': ((13, 11, 10),),
    '@Image@$bctr$quiuiuiui': (
        (18, 5, 6), (23, 2, 2), (41, 5, 4)),
    '@AnimationObject@$bctr$qv': ((10, 5, 6), (15, 2, 2), (33, 5, 4)),
    '@AnimationObject@GetPixel$qii': (
        (32, 8, 4), (64, 4, 8), (82, 3, 2), (167, 6, 6), (219, 3, 2)),
    CLEAR_OFFSCREEN: (
        (10, 5, 3), (23, 3, 3), (29, 6, 5), (163, 2, 2), (179, 13, 2), (209, 8, 4), (238, 2, 2),
        (254, 13, 2), (284, 8, 4), (383, 3, 3), (393, 0, 7), (394, 9, 0), (406, 4, 4),
        (440, 0, 7), (441, 9, 0), (453, 4, 4), (566, 3, 3), (572, 6, 5), (636, 3, 3),
        (646, 3, 3), (672, 3, 3), (743, 12, 16), (758, 77, 163)),
    COPY_OBJECT: (
        (10, 5, 3), (36, 3, 3), (105, 3, 3), (141, 4, 7), (152, 0, 7), (153, 0, 5),
        (156, 11, 0), (170, 0, 3), (171, 17, 9), (195, 0, 7), (196, 0, 5), (199, 10, 0),
        (212, 0, 3), (213, 21, 13), (292, 4, 7), (300, 2, 2), (309, 2, 3), (329, 7, 4),
        (339, 9, 12), (367, 7, 7), (400, 6, 9), (409, 6, 4), (418, 9, 12), (446, 7, 7),
        (476, 0, 15), (484, 4, 4), (502, 3, 2), (563, 12, 3), (579, 0, 3), (582, 2, 21),
        (591, 22, 5), (616, 64, 0), (685, 1, 10), (688, 3, 13), (706, 34, 0), (741, 6, 5),
        (755, 2, 2), (767, 8, 3), (785, 2, 2), (797, 10, 5), (817, 2, 2), (829, 8, 20),
        (844, 9, 18), (861, 131, 121)),
    '@AnimationObject@GetLastTimeDrawn$qv': ((13, 9, 7),),
    '@CRandomEvent@$bctr$qs': ((37, 2, 2), (63, 5, 6)),
    '@CLandmark@InitData$qs': ((35, 5, 6),),
    '@CLandmark@JounalEntry$qv': ((86, 2, 2), (96, 0, 5), (108, 7, 2)),
    '@CLandmark@GetAnimalFreq$qv': ((35, 7, 3),),
    '@CLandmark@GetTalkerNameID$qs': ((10, 6, 0), (19, 1, 0), (26, 1, 6)),
    '@CLandmark@GetTalkerTextID$qs': ((10, 6, 0), (19, 1, 0), (26, 1, 6)),
    '@CLandmark@GetTalkerWaveID$qs': ((10, 6, 0), (19, 1, 0), (26, 1, 6)),
    '@CLandmark@GetRiverWidth$qv': ((38, 8, 4),),
    '@CLandmark@GetRiverDepth$qv': ((26, 2, 2), (37, 9, 7)),
    '@CLandmark@GetCost$qss': (
        (20, 2, 2), (30, 7, 2), (51, 13, 6), (75, 8, 4), (87, 2, 7)),
    '@SETUPTRADE$QSS': (
        (72, 4, 2), (100, 2, 2), (186, 2, 2), (191, 17, 2), (227, 2, 2),
        (248, 2, 17), (252, 2, 2), (308, 3, 3), (326, 2, 2), (337, 5, 4),
        (349, 2, 2), (408, 5, 4), (420, 12, 11), (666, 2, 2), (672, 5, 4),
        (693, 2, 2), (788, 3, 2)),
    '@GETTRADERTEXT$QV': ((15, 2, 2), (19, 0, 4), (31, 6, 2)),
    '@LogClass@AddEntry$qnzc': (
        (36, 7, 5), (95, 5, 4), (205, 3, 3), (215, 3, 3), (332, 2, 2), (342, 3, 3), (350, 5, 7),
        (491, 3, 2)),
    '@LogClass@$bctr$quiuiui': (
        (23, 2, 2), (41, 5, 4), (52, 10, 18), (75, 2, 2), (95, 3, 3),
        (217, 4, 3), (275, 4, 3), (318, 3, 3), (444, 9, 0), (513, 3, 3)),
    '@DrawBtn$quin17tagDRAWITEMSTRUCTui': (
        (59, 2, 2), (61, 3, 3), (67, 6, 5), (92, 3, 3), (114, 3, 3), (120, 2, 2),
        (125, 6, 5), (150, 3, 3), (156, 2, 2), (161, 6, 5), (186, 3, 3), (208, 3, 3)),
    '@InitTravelDlg$qui': ((211, 5, 4), (1222, 3, 3)),
    '@MainWindow@ToggleItem$qii': ((46, 3, 2),),
    'WINMAIN': (
        (23, 2, 2), (82, 7, 4), (121, 2, 4), (165, 7, 10), (184, 2, 2), (192, 0, 1), (193, 3, 3),
        (199, 0, 1), (200, 3, 3), (214, 0, 1), (215, 3, 3), (224, 3, 2)),
    '@GetPointer$qui': ((20, 9, 0),),
    '@MainWindow@InitPalette$qv': (
        (41, 7, 4), (66, 2, 2), (100, 2, 2), (114, 2, 5), (449, 3, 2)),
    '@MainWindow@$bctr$qv': (
        (15, 7, 8), (39, 5, 4), (329, 0, 1), (330, 3, 3), (342, 0, 1), (343, 3, 3),
        (355, 0, 1), (356, 3, 3), (369, 3, 3), (382, 3, 3), (394, 0, 1), (395, 3, 3),
        (423, 3, 3), (458, 3, 3), (472, 3, 3)),
    '@MainWindow@$bdtr$qv': ((14, 10, 10),),
    '@DrawLegendItem$quin17tagDRAWITEMSTRUCT': (
        (26, 9, 0), (48, 3, 3), (63, 8, 6), (98, 8, 7), (134, 8, 6), (492, 2, 8)),
    '@InitLegendDlg$qui': (
        (181, 4, 3), (186, 3, 3), (212, 3, 3), (314, 2, 2), (366, 4, 3)),
    '@LEGENDDLGPROC$QUIUSUSL': (
        (24, 2, 2), (34, 5, 5), (45, 6, 2), (59, 3, 3), (65, 2, 2), (75, 9, 0), (100, 12, 11),
        (119, 3, 3), (125, 2, 0), (149, 2, 8), (158, 3, 3), (221, 3, 2), (244, 0, 1), (247, 1, 0),
        (269, 2, 2), (289, 2, 2), (306, 3, 3), (312, 3, 3), (323, 2, 2), (350, 6, 6), (358, 3, 2)),
    '@CLandmark@GetRiverDifficulty$qv': ((35, 8, 4),),
    # BC5 keeps each GetWindowLong result in DX:AX,
    # tests the low byte of itemState and uses distinct return paths.
    HUNT_RESULTS_PROC: (
        (46, 3, 3), (286, 5, 6), (324, 3, 3), (330, 9, 14), (388, 4, 6), (419, 3, 4),
        (427, 2, 5), (437, 9, 0), (452, 5, 6), (511, 3, 3), (541, 3, 4), (562, 3, 3),
        (615, 3, 6), (626, 9, 0), (655, 3, 3), (661, 11, 18), (680, 9, 0), (742, 3, 3),
        (781, 2, 2), (786, 6, 5), (874, 2, 5), (883, 2, 2), (896, 9, 10)),
    # The trade dialogs share the Display calls for owner-drawn buttons
    # on different branches. Keep the calls aligned with their NE imports.
    TRADE_DUDE: (
        (30, 3, 3), (46, 3, 3), (61, 5, 6), (429, 5, 4), (574, 8, 2), (599, 2, 2),
        (630, 5, 3), (1023, 3, 3), (1034, 9, 0), (1082, 5, 4), (1259, 3, 3), (1267, 2, 2),
        (1271, 10, 9), (1291, 2, 2), (1301, 8, 6), (1359, 3, 3), (1408, 2, 2), (1423, 5, 3),
        (1454, 3, 3), (1465, 5, 6), (1503, 9, 0), (1583, 5, 6), (1599, 3, 6), (1618, 9, 0),
        (1680, 3, 3), (1688, 2, 2), (1698, 2, 2), (1719, 0, 38), (1731, 6, 5), (1740, 43, 5),
        (1790, 2, 2), (1800, 2, 2), (1821, 0, 38), (1833, 40, 2), (1880, 2, 2), (1890, 2, 2),
        (1911, 0, 38), (1923, 40, 0), (1965, 2, 5), (1975, 9, 0), (2050, 9, 7)),
    TRADE_PROC: (
        (30, 3, 3), (46, 3, 3), (61, 5, 6), (98, 3, 3), (106, 3, 3), (128, 9, 0),
        (259, 3, 3), (267, 2, 2), (271, 5, 6), (281, 4, 2), (295, 2, 2), (311, 3, 0),
        (316, 3, 6), (327, 5, 6), (401, 5, 6), (417, 3, 3), (479, 2, 2), (550, 5, 3),
        (558, 3, 3), (577, 9, 0), (639, 3, 3), (652, 2, 2), (673, 0, 23), (681, 6, 5),
        (690, 28, 5), (730, 2, 2), (751, 0, 19), (763, 21, 2), (796, 2, 2), (817, 0, 23),
        (825, 25, 0), (852, 3, 5), (863, 9, 0), (888, 2, 2), (893, 4, 4), (905, 9, 0),
        (933, 3, 3), (1034, 6, 5)),
    TRADE_INIT: (
        (92, 5, 4), (1472, 2, 2), (1542, 8, 2)),
    TRADE_HANDLE: (
        (26, 9, 0), (90, 2, 2), (93, 5, 4), (120, 2, 2), (154, 5, 4), (166, 2, 2),
        (220, 5, 6), (259, 4, 2), (284, 2, 2), (288, 2, 2)),
    # BC5 uses doubleword pushes for cursor IDs, keeps far pointers
    # in DX:AX after GetWindowLong and shares different return paths.
    LOCAL_WND_PROC: (
        (27, 3, 3), (43, 3, 3), (50, 11, 3), (67, 0, 1), (68, 3, 3),
        (80, 0, 1), (81, 3, 3), (95, 2, 2), (103, 0, 1), (104, 3, 3),
        (172, 4, 3), (193, 3, 3), (202, 0, 1), (203, 3, 3), (211, 13, 11),
        (239, 3, 3), (301, 2, 2), (310, 4, 3), (321, 8, 8), (340, 2, 2),
        (363, 2, 2), (379, 2, 2), (394, 4, 3), (422, 3, 3), (433, 3, 3),
        (439, 3, 3), (594, 3, 3), (601, 2, 2), (636, 5, 6), (724, 7, 5),
        (736, 2, 2), (740, 5, 6), (750, 10, 2), (770, 2, 2), (780, 7, 17),
        (797, 2, 2), (803, 2, 2), (848, 11, 2), (892, 3, 3), (898, 3, 3),
        (905, 2, 2), (913, 0, 1), (914, 3, 3), (944, 2, 2), (952, 0, 1),
        (953, 3, 3), (977, 3, 3), (983, 2, 2), (988, 2, 2), (1003, 8, 5),
        (1014, 2, 2), (1019, 2, 2), (1034, 8, 5), (1065, 3, 3), (1098, 3, 3),
        (1104, 3, 2), (1113, 0, 1), (1114, 3, 3), (1177, 5, 6), (1225, 3, 7),
        (1234, 0, 1), (1235, 3, 3), (1270, 5, 4), (1332, 5, 6), (1360, 3, 8),
        (1369, 0, 1), (1370, 3, 3), (1431, 8, 32), (1445, 0, 1), (1446, 3, 3),
        (1491, 8, 8), (1505, 0, 1), (1506, 3, 3), (1551, 5, 6), (1582, 8, 3),
        (1596, 0, 1), (1597, 3, 3), (1648, 31, 9), (1694, 0, 1), (1695, 3, 3),
        (1731, 5, 6), (1771, 4, 2), (1802, 3, 3), (1929, 10, 7), (2010, 5, 6),
        (2164, 3, 3), (2182, 0, 1), (2183, 3, 3), (2198, 3, 3), (2207, 0, 1),
        (2208, 3, 3), (2253, 5, 6), (2301, 3, 3), (2356, 3, 3), (2375, 3, 3),
        (2396, 3, 3), (2405, 0, 1), (2406, 3, 3), (2451, 7, 8), (2464, 0, 1),
        (2465, 3, 3), (2510, 5, 6), (2538, 3, 2), (2547, 0, 1), (2548, 3, 3),
        (2584, 5, 6), (2632, 3, 3), (2655, 2, 5)),
    GUIDE_PROC: (
        (30, 3, 3), (46, 3, 3), (53, 6, 3), (67, 5, 6), (474, 5, 4), (691, 8, 2), (747, 3, 3),
        (1154, 3, 3), (1190, 3, 3), (1201, 9, 0), (1266, 5, 4), (1523, 3, 3), (1531, 2, 2),
        (1535, 10, 9), (1555, 2, 2), (1568, 5, 3), (1605, 3, 3), (1611, 3, 3), (1633, 3, 3),
        (1643, 3, 3), (1649, 3, 3), (1702, 3, 3), (1773, 3, 3), (1784, 5, 6), (1833, 5, 6),
        (1849, 3, 6), (1868, 9, 0), (1923, 2, 2), (1928, 8, 7), (1945, 12, 11), (1974, 10, 2),
        (2081, 5, 13), (2089, 11, 9), (2109, 12, 11), (2138, 14, 2), (2169, 2, 2), (2188, 2, 2),
        (2207, 2, 2), (2226, 2, 2), (2245, 5, 17), (2259, 12, 11), (2288, 10, 2), (2395, 2, 8),
        (2399, 3, 5), (2411, 12, 11), (2546, 3, 3), (2568, 3, 3), (2615, 5, 6), (2943, 3, 3),
        (2980, 3, 3), (2985, 3, 2)),
    GUIDE_INDEX_PROC: (
        (30, 3, 3), (46, 3, 3), (53, 6, 3), (67, 5, 6), (403, 0, 1), (406, 1, 0), (467, 2, 2),
        (537, 8, 2), (593, 3, 3), (734, 3, 5), (745, 9, 0), (859, 3, 3), (912, 3, 3), (983, 3, 3),
        (994, 5, 6), (1043, 5, 6), (1059, 3, 6), (1078, 9, 0), (1140, 3, 3), (1153, 2, 2),
        (1174, 10, 2), (1205, 5, 13), (1213, 6, 5), (1231, 2, 2), (1252, 14, 2), (1283, 2, 14),
        (1297, 2, 2), (1318, 10, 2), (1349, 2, 8), (1353, 3, 5), (1402, 8, 6)),
    WILL_VALL_PROC: (
        (30, 3, 3), (46, 3, 3), (61, 5, 6), (293, 2, 2), (345, 8, 2), (370, 2, 2), (401, 5, 2),
        (519, 2, 3), (529, 9, 0), (649, 3, 3), (657, 2, 2), (661, 10, 9), (681, 2, 2), (691, 11, 9),
        (750, 3, 3), (754, 3, 3), (774, 5, 6), (801, 6, 6), (827, 3, 3), (835, 3, 3), (855, 9, 0),
        (874, 3, 3), (903, 3, 3), (915, 3, 3), (919, 3, 3), (932, 3, 3), (936, 3, 3), (997, 5, 6),
        (1013, 0, 3), (1020, 4, 4), (1032, 9, 0), (1047, 3, 3), (1065, 3, 3), (1077, 3, 3),
        (1094, 3, 3), (1110, 3, 3), (1133, 11, 10), (1159, 3, 3), (1201, 3, 3), (1226, 2, 3),
        (1260, 2, 3), (1281, 2, 3), (1302, 9, 7)),
    DEATH_PROC: (
        (30, 3, 3), (46, 3, 3), (61, 5, 6), (554, 5, 2), (681, 8, 2), (706, 2, 2), (737, 5, 3),
        (958, 3, 3), (969, 9, 0), (989, 5, 4), (1172, 3, 3), (1180, 2, 2), (1184, 10, 9),
        (1204, 2, 2), (1214, 11, 9), (1293, 3, 3), (1304, 5, 6), (1328, 9, 0), (1476, 5, 6),
        (1492, 3, 6), (1511, 9, 0), (1573, 3, 3), (1581, 2, 2), (1591, 2, 2), (1612, 10, 2),
        (1662, 5, 13), (1670, 6, 5), (1683, 2, 2), (1693, 2, 2), (1714, 14, 2), (1745, 2, 2),
        (1764, 2, 14), (1773, 2, 2), (1783, 2, 2), (1804, 10, 2), (1854, 2, 8), (1858, 3, 5),
        (1866, 2, 2), (1876, 4, 4), (1931, 5, 6), (1989, 6, 3), (2021, 3, 4)),
    EPITAPH_PROC: (
        (31, 3, 3), (47, 3, 3), (62, 5, 6), (601, 2, 2), (671, 8, 2), (696, 2, 2), (727, 5, 3),
        (870, 3, 3), (881, 9, 0), (995, 3, 3), (1003, 2, 2), (1007, 10, 9), (1027, 2, 2),
        (1037, 11, 7), (1099, 2, 2), (1136, 5, 3), (1151, 3, 5), (1162, 5, 6), (1295, 5, 6),
        (1311, 3, 6), (1330, 9, 0), (1392, 3, 3), (1405, 2, 2), (1426, 10, 2), (1457, 5, 13),
        (1465, 6, 5), (1483, 2, 2), (1504, 14, 2), (1535, 2, 14), (1549, 2, 2), (1570, 10, 2),
        (1601, 2, 8), (1605, 2, 5), (1722, 9, 6)),
    SCORE_PROC: (
        (30, 3, 3), (46, 3, 3), (61, 5, 6), (84, 3, 3), (88, 6, 3),
        (102, 9, 0), (196, 3, 3), (204, 2, 2), (208, 10, 9), (228, 2, 2),
        (238, 11, 9), (358, 3, 3), (369, 5, 6), (461, 9, 0), (596, 6, 4),
        (684, 6, 4), (717, 5, 6), (733, 3, 6), (752, 9, 0), (814, 3, 3),
        (853, 2, 2), (858, 6, 5), (946, 3, 3), (985, 3, 2)),
    # CWDE replaces MOVSX, ADD replaces SHL, and IMUL reads subTotal
    # from the stack instead of saving the multiplier in EDX.
    SCORE_INIT: (
        (328, 4, 2), (365, 4, 2), (430, 2, 2), (457, 6, 4),
        (490, 4, 2), (521, 4, 2), (811, 12, 5)),
    '_raftaccident': ((305, 2, 2), (310, 2, 2), (323, 2, 2), (325, 7, 5), (346, 2, 2)),
    # Thief doubles with ADD and compares the two halves of a long.
    # BC5 also folds branches in DaysEvents and shares a SetEvent call.
    '@CThief@DoEvent$qv': (
        (57, 7, 7), (298, 2, 2), (346, 4, 0), (353, 6, 11), (379, 0, 9),
        (381, 11, 0), (435, 3, 3), (447, 2, 2), (452, 2, 2), (499, 2, 2),
        (566, 3, 3)),
    '_DaysEvents': (
        (359, 2, 2), (364, 2, 2), (369, 2, 2), (374, 2, 2),
        (379, 2, 2), (384, 2, 2), (389, 2, 2), (393, 5, 4),
        (403, 3, 3), (409, 5, 4), (430, 3, 3), (506, 3, 3),
        (524, 3, 3), (541, 3, 3), (555, 3, 3), (575, 3, 3),
        (595, 3, 3), (631, 3, 3), (653, 3, 3), (671, 3, 3),
        (679, 3, 3), (692, 3, 3), (707, 3, 3), (721, 3, 3),
        (734, 3, 3), (749, 3, 3), (770, 3, 3), (811, 3, 3),
        (826, 3, 3), (835, 3, 3), (842, 3, 3), (873, 11, 12),
        (935, 3, 3), (944, 3, 3), (957, 3, 3), (972, 3, 3),
        (983, 3, 3), (991, 3, 3), (1018, 2, 2), (1023, 2, 2),
        (1029, 0, 8), (1030, 3, 3), (1034, 10, 2), (1048, 3, 3),
        (1054, 2, 2), (1061, 3, 3), (1067, 8, 11), (1076, 3, 3),
        (1090, 3, 3), (1099, 2, 2), (1106, 3, 3), (1112, 2, 2),
        (1119, 3, 3), (1125, 2, 2), (1129, 7, 2), (1141, 3, 3),
        (1147, 8, 11)),
    # A shorter conditional and addition move the remaining calls by five bytes.
    '@CSickPerson@DoEvent$qv': (
        (136, 3, 3), (197, 3, 3), (204, 2, 2), (225, 5, 2), (265, 2, 2),
        (292, 3, 3), (309, 3, 3), (322, 2, 2), (332, 6, 4), (349, 3, 3),
        (403, 3, 3), (446, 3, 3), (469, 3, 3), (585, 3, 3)),
    '@CUserGame@InitMonth$qs': (
        (80, 7, 7), (206, 4, 2), (213, 2, 0)),
    '@CUserGame@InitOccupation$qs': ((29, 7, 7), (120, 5, 4)),
    '@CUserGame@InitNames$qv': (
        (21, 2, 2), (41, 2, 2), (55, 2, 2), (70, 2, 2), (86, 5, 3),
        (118, 3, 3), (128, 2, 2), (144, 3, 3)),
    '@CUserGame@UpdateLandmark$qs': (
        (26, 3, 3), (47, 4, 4), (55, 21, 22), (87, 3, 3), (112, 3, 3)),
    '@CUserGame@UpdateWeather$qv': (
        (79, 7, 7), (132, 2, 2), (146, 2, 4), (198, 3, 3), (204, 2, 2),
        (221, 2, 4), (329, 7, 7)),
    '@CUserGame@ANewDay$qi': (
        (30, 8, 7), (41, 8, 7), (52, 6, 5), (80, 3, 3), (96, 3, 3),
        (112, 3, 3), (130, 3, 3), (171, 3, 3), (184, 3, 3), (197, 3, 3)),
    '@GetLastDlgLoc$qnzcn7tagRECT': (
        (66, 10, 5), (111, 3, 3), (150, 5, 4), (172, 5, 4), (198, 3, 3), (238, 5, 4), (283, 3, 3),
        (365, 3, 3), (391, 7, 4), (424, 2, 2), (436, 2, 2), (447, 2, 2), (459, 2, 2), (464, 8, 6)),
    '@OTMSGBOXPROC$QUIUSUSL': (
        (33, 3, 3), (49, 3, 3), (719, 2, 2), (825, 8, 2),
        (850, 2, 2), (881, 5, 3), (1044, 3, 5), (1055, 9, 0),
        (1075, 5, 4), (1212, 3, 3), (1271, 3, 3), (1312, 3, 3),
        (1417, 3, 6), (1436, 9, 0), (1486, 3, 3), (1505, 2, 2),
        (1526, 14, 2), (1557, 2, 14), (1576, 5, 5), (1584, 6, 5),
        (1598, 2, 2), (1608, 2, 2), (1629, 14, 2), (1660, 2, 2),
        (1679, 2, 14), (1699, 2, 2), (1720, 14, 2), (1751, 2, 14),
        (1770, 2, 2), (1774, 2, 3), (1787, 2, 2), (1792, 4, 4),
        (1810, 2, 3), (1826, 2, 3), (1842, 12, 9)),
    '@OTMessageBox$quinxzct2ui': ((64, 2, 2), (70, 5, 6), (75, 2, 2), (81, 5, 6)),
    # BC5 uses a single near JE for the null pointer check.
    '@MapClass@$bdtr$qv': ((20, 5, 4),),
    # The two branches each subtract the bitmap width in BC5.
    # BC5 shares the last event bitmap call where the CD shares the first.
    # BC5 shortens the null check and combines resource arguments into
    # doubleword pushes. The ox constructor also shares less positioning code.
    '@LandmarkDisplay@$bctr$quiuiui': (
        (14, 4, 0), (23, 2, 2), (41, 5, 4), (67, 4, 8), (76, 5, 6),
        (135, 3, 3), (181, 0, 7), (184, 8, 0), (203, 7, 7), (296, 5, 6),
        (471, 5, 6), (512, 1, 0)),
    '@MapClass@$bctr$quiui': (
        (23, 2, 2), (41, 5, 4), (67, 2, 2), (76, 5, 6),
        (117, 3, 3), (166, 12, 10), (214, 2, 2), (219, 4, 3),
        (305, 5, 6), (380, 5, 6), (455, 5, 6), (530, 5, 6),
        (620, 3, 3)),
    '@TrottyOxClass@$bctr$quiuiui': (
        (23, 2, 2), (42, 5, 4), (202, 2, 2), (211, 5, 6),
        (270, 3, 3), (321, 12, 10), (799, 2, 2), (1164, 5, 4),
        (1298, 2, 2), (1308, 2, 7)),
    '@TrottyOxClass@DisplayRandomEvent$quii': (
        (25, 9, 9), (45, 15, 2), (71, 2, 2), (84, 2, 2),
        (97, 2, 2), (110, 2, 14), (121, 3, 3)),
    # BC5 tests AL instead of AX for the six wagon condition flags.
    '@TrottyOxClass@DisplayWagonCondition$qui': (
        (30, 5, 4), (51, 3, 2), (79, 3, 3), (125, 3, 3),
        (144, 3, 2), (172, 2, 2), (190, 3, 2), (218, 2, 2),
        (236, 3, 2), (264, 2, 2), (282, 3, 2)),
    # The sky fades use near branches, different spills and ADD for doubling.
    '@TrottyOxClass@UpdateColors$qi': (
        (24, 3, 3), (147, 5, 4), (170, 5, 4), (222, 5, 4),
        (373, 3, 3), (450, 2, 10), (460, 7, 1), (507, 2, 10),
        (517, 7, 1), (543, 3, 3), (549, 5, 4), (572, 5, 4),
        (624, 5, 4), (651, 2, 2), (672, 2, 2), (706, 2, 2),
        (726, 2, 2), (757, 2, 2), (778, 2, 2)),
    '@TrottyOxClass@$bdtr$qv': ((22, 5, 4),),
    '@TrottyOxClass@SetLandmark$quiui': ((144, 2, 2), (154, 2, 7)),
    # BC5 sign extends with CWDE and folds oldLoc + 4 into LEA.
    '@TrottyOxClass@UpdateLandmark$quli': (
        (39, 4, 2), (146, 8, 8), (171, 2, 2), (181, 2, 7),
        (223, 5, 3), (233, 2, 2), (238, 5, 3)),
    '@TrottyOxClass@AnimateOx$quiul': ((47, 8, 4), (55, 2, 2), (82, 3, 0)),
    '@RiverCrossClass@$bctr$quisi': (
        (20, 2, 2), (39, 5, 4), (364, 4, 3), (387, 4, 3), (470, 3, 3), (491, 3, 3), (497, 4, 3),
        (580, 3, 3), (609, 3, 3), (708, 4, 3), (796, 3, 3), (817, 3, 3), (825, 5, 4), (902, 4, 3),
        (990, 3, 3), (1012, 3, 3), (1018, 4, 3), (1104, 3, 3), (1127, 3, 3), (1133, 4, 3),
        (1219, 3, 3), (1242, 3, 3), (1248, 4, 3), (1334, 3, 3), (1357, 3, 3), (1363, 4, 3),
        (1449, 3, 3), (1472, 3, 3), (1620, 4, 3)),
    '@RiverCrossClass@$bdtr$qv': ((19, 5, 4),),
    RIVER_SETUP: ((48, 3, 3), (259, 3, 2)),
    # RIVER.CPP tests the full unsigned long tick count. BC5 tests its
    # low byte. Branch displacements and same-segment calls can also move.
    '@RiverCrossClass@MoveDebris$qul': (
        (10, 8, 4), (51, 3, 3), (81, 3, 3), (150, 3, 3), (244, 3, 3),
        (271, 3, 3)),
    '@RiverCrossClass@MoveFerryBreak$qul': (
        (10, 8, 4), (20, 3, 3), (36, 3, 3), (176, 3, 3), (198, 3, 3),
        (263, 3, 3), (269, 3, 3), (286, 3, 3), (358, 3, 3), (427, 3, 3),
        (433, 2, 2), (450, 3, 3), (458, 2, 2), (460, 8, 4), (487, 3, 3)),
    '@RiverCrossClass@MoveFerryOK$qul': ((10, 8, 4),),
    '@RiverCrossClass@MoveFloatOK$qul': ((10, 8, 4),),
    '@RiverCrossClass@MoveFloatTip$qul': (
        (10, 8, 4), (20, 3, 3), (36, 3, 3), (176, 3, 3), (198, 3, 3),
        (263, 3, 3), (269, 3, 3), (286, 3, 3), (313, 3, 3), (319, 2, 2),
        (336, 3, 3), (344, 2, 2), (346, 8, 4), (373, 3, 3)),
    '@RiverCrossClass@MoveFordOK$qul': (
        (18, 8, 4), (28, 3, 3), (130, 2, 2), (132, 8, 4), (206, 2, 2),
        (208, 8, 4)),
    # In TRAVEL the shorter flag tests also change branches and local
    # calls. DoRest uses a shorter branch. OnTheTrail jumps directly to its epilogue.
    '@TravelClass@CheckContinue$qui': (
        (44, 3, 2), (124, 3, 3), (143, 3, 2), (169, 2, 2), (187, 3, 2),
        (213, 2, 2), (231, 3, 2)),
    '@TravelClass@Continue$qui': (
        (120, 2, 2), (138, 3, 2), (152, 3, 3), (217, 3, 3), (241, 3, 3),
        (301, 3, 3), (316, 3, 3), (324, 2, 2)),
    '@TravelClass@ContinueFromLandmark$qui': (
        (103, 2, 2), (121, 3, 2), (180, 3, 3), (214, 2, 2)),
    '@TravelClass@DoRest$qui': ((48, 5, 4), (156, 3, 3)),
    '@TravelClass@OnTheTrail$qv': ((88, 2, 2),),
    '@TravelClass@Update$qui': (
        (127, 2, 2), (138, 2, 2), (149, 2, 2), (169, 2, 2), (189, 2, 2),
        (226, 3, 2), (249, 3, 3), (255, 2, 2), (273, 3, 2), (276, 2, 2),
        (294, 3, 2), (308, 3, 3), (336, 3, 3), (350, 3, 3), (363, 3, 3),
        (408, 3, 3), (430, 3, 3)),
    # The instance is passed on the stack in both versions. BC5 also
    # stores hGlobal on the stack. The CD keeps that handle in DI.
    '@RaisedPanel@LoadRes$quiui': (
        (10, 5, 3), (19, 7, 4), (53, 2, 3), (57, 5, 9), (67, 9, 9),
        (85, 3, 3), (99, 15, 13), (121, 3, 3), (128, 3, 3), (142, 1, 3),
        (148, 1, 3), (157, 7, 5)),
    # Display and LoadDIB differ only in branches. LoadRes also differs
    # in the right edge and a relative call.
    '@DIBObj@Display$quiii': ((33, 3, 3), (67, 5, 4), (353, 3, 2)),
    '@DIBObj@LoadDIB$quiuiiiii': (
        (219, 3, 3), (515, 2, 2), (542, 2, 2), (547, 13, 10)),
    '@DIBObj@LoadRes$quiui': (
        (22, 7, 4), (59, 2, 2), (77, 4, 7), (155, 12, 10), (248, 3, 3), (276, 3, 2)),
    '@TravelClass@DisplayWeather$qui': ((41, 9, 6), (53, 1, 1)),
    '@TravelClass@UpdateConditions$qui': (
        (1211, 3, 3), (1230, 3, 2), (1254, 3, 3), (1273, 3, 2),
        (1297, 3, 3), (1339, 2, 2), (1357, 3, 2)),
    '@TravelClass@EstimateDistance$qnit1': ((51, 4, 2), (114, 3, 3)),
    '@InitWelcomeDlg$qui': ((313, 5, 4),),
    '@InitStartDateDlg$qui': ((382, 5, 4),),
    # BC5 shares the allocation result reload between both paths.
    '@InitPartyStatusDlg$qui': ((321, 2, 2), (355, 8, 2)),
    '@UpdatePartyStatusDlg$qui': (
        (671, 2, 2), (2193, 3, 3), (2225, 5, 4), (2297, 5, 4),
        (2351, 3, 3), (2371, 5, 4), (2388, 2, 2), (2391, 5, 4),
        (2413, 5, 4), (2438, 5, 4), (2547, 3, 3)),
    '@TravelClass@UpdateTicCounts$qv': ((50, 4, 2), (88, 4, 2)),
}


# The 5.02 distribution identifies itself as 5.2 in its OMF translator
# comment. In these five units it keeps the full 16-bit flag tests.
BC502_SHA256 = '2bb13b2f8d26d1819b6daf28033c6ece38a6d3e22198d011d897a59e8adcacc0'
BC502_UNITS = {'gameitems', 'usergame', 'toggle', 'travel', 'trvbox'}
BC502_EXACT = {
    '@CUserGame@SetOxen$qs', '@CUserGame@SetWheels$qs', '@CUserGame@SetAxles$qs',
    '@CUserGame@SetTongues$qs', '@CUserGame@ANewDay$qi', '@MainWindow@ToggleItem$qii',
    '@TravelClass@CheckContinue$qui', '@TravelClass@Update$qui',
    '@TravelClass@UpdateConditions$qui', '@DrawBtn$quin17tagDRAWITEMSTRUCTui',
    '@TrottyOxClass@DisplayWagonCondition$qui',
}

# Keep the CD hashes in RESIZED_WIP common to both profiles. Each entry
# below holds the 5.02 loader sites, complete projected hash and every
# remaining instruction difference. Only a short jump differs in the first
# two routines. AnimateOx still tests a word instead of a dword and
# reuses a far pointer.
BC502_WIP = {
    '@TravelClass@Continue$qui': (
        {}, '6abb215939b41c3f986d2a4edbf34cd4855d993b5a7d5a078b135a8592d51e44',
        ((324, 2, 2),)),
    '@TravelClass@ContinueFromLandmark$qui': (
        {}, 'eed4b42699d5c4df8801b2c464f288442e1cada355cbc980f1e07d3290afb361',
        ((214, 2, 2),)),
    '@TrottyOxClass@AnimateOx$quiul': (
        {113: 119, 195: 201, 312: 318},
        '74539aa2f0c03d11a96660a04ca2a03428910a570a1f5f417ebc87d898801aa0',
        ((47, 8, 5), (55, 2, 2), (82, 3, 0))),
}


BC502_RETURNS = {
    '@TravelClass@Continue$qui', '@TravelClass@ContinueFromLandmark$qui',
}


def uses_bc502(obj):
    translators = [record for kind, record in omf_records(obj)
                   if kind == 0x88 and record.startswith(b'\x00\x00')]
    check(translators in ([b'\x00\x00\x14TC86 Borland C++ 5.0'],
                          [b'\x00\x00\x14TC86 Borland C++ 5.2']),
          'Unexpected Borland OMF translator')
    return translators[0].endswith(b'5.2')


def verify_compiler_502(path):
    check(digest(path.read_bytes()) == BC502_SHA256, 'Unexpected Borland 5.02 compiler')


def verify_unit_compiler(unit, obj, mixed):
    check(uses_bc502(obj) == (mixed and unit in BC502_UNITS),
          f'Unexpected compiler profile in {unit}')


def verify_return_path(original, projected, site):
    """Follow the CD's shared short jump and BC5's direct jump independently."""
    def destination(body, start):
        check(0 <= start < len(body)-1 and body[start] == 0xeb, 'Invalid return jump')
        return start + 2 + struct.unpack_from('<b', body, start+1)[0]

    shared = destination(original, site)
    direct = destination(projected, site)
    check(0 <= shared < site < direct < min(len(original), len(projected)) and
          destination(original, shared) == destination(projected, shared) == direct,
          'Different return destinations')
    return dict(jump=site, original_via=shared, destination=direct)


def instruction_differences(name, original, projected, spans):
    """Report both instruction streams after checking both complete hashes."""
    rows = []
    old = new = 0
    for offset, before, after in spans:
        at = new + offset - old
        check(offset >= old and original[old:offset] == projected[new:at],
              f'Unreported instruction difference in {name}')
        left, right = original[offset:offset+before], projected[at:at+after]
        check(len(left) == before and len(right) == after and left != right,
              f'Invalid instruction span in {name}')
        rows.append(dict(original_offset=offset, candidate_offset=at,
                         original=left.hex(), candidate=right.hex()))
        old, new = offset + before, at + after
    check(original[old:] == projected[new:], f'Unreported trailing difference in {name}')
    return rows


def verify_travel_init(original, projected, resolved):
    """Check the four constructor pointers and the timer callback in place."""
    check(len(original) == len(projected) == 2391, 'Unexpected travel initialization size')
    sites = (71, 101, 130, 160, 2350)
    for site in sites:
        check(original[site:site+4] == projected[site:site+4] == b'\x6a\x00\x6a\x00',
              'Unexpected travel null argument')
        check(any(r['kind'] == 'far' and r['offset'] == site + 5 for r in resolved),
              'Missing travel initialization call')
    calls = [r['offset'] + 2 for r in resolved if r['kind'] == 'same_segment']
    check(len(calls) == 5, 'Missing travel initialization calls')
    for site in calls:
        check(word(original, site) == word(projected, site), 'Incorrect travel initialization call')
    check(original == projected, 'Unexpected travel initialization difference')
    check(digest(original) == '87aa2f576e282d770dd5f86aaa73e8c70f373e18471ee5a80d6cfd973589b7e3',
          'Unexpected travel initialization hash')
    return list(sites)


def debug_publics(db):
    publics = {}
    for index in range(1, db.public_count + 1):
        public = db.symbol(index)
        publics.setdefault(public['name'], []).append(public)
    return publics


def dialog_callback(db, module):
    # A static DLGPROC lives inside the parent callback's lexical scope.
    address, procedure = {'WHOAMI': ('14:0000', WHO_AM_I), 'STORE': ('16:0000', STORE_PROC)}[module]
    procs = [fn for fn in db.indexed_functions if fn['address'] == address]
    check(len(procs) == 1 and procs[0]['symbol']['name'] == procedure,
          f'Missing {module} dialog procedure')
    symbols = [sym for scope in procs[0]['scopes'] for sym in scope['symbols']
               if sym['name'] == 'dlgProc']
    check(len(symbols) == 1 and symbols[0]['flags'] == 0 and
          symbols[0]['type'] == 'function returning int16 far *',
          f'Invalid {module} dialog pointer')
    return symbols


def verify_owned_segments(exe, db, publics, layout, data, report):
    """Validate complete OMF contributions, including unreferenced fields."""
    ne = struct.unpack_from('<I', exe, 60)[0]
    dgroup = word(exe, ne+0x0e)
    segment = ne + word(exe, ne+0x22) + 8*(dgroup-1)
    base = word(exe, segment) << word(exe, ne+0x32)
    length = word(exe, segment+2) or 65536
    check(base and word(exe, segment+4) & 1, 'Missing DGROUP segment')
    table = base + length
    relocations = [struct.unpack_from('<BBHHH', exe, table+2+8*i)
                   for i in range(word(exe, table))]
    fields = {}
    for seg, (module, start, entries) in layout.items():
        matches = [m for m in db.modules[1:] if db.names[m[0]] == module]
        check(len(matches) == 1, f'Missing or ambiguous module {module}')
        first, count = matches[0][2:4]
        offset = 0
        for name, typename, size, allowed in entries:
            if name.startswith(('_', '@')):
                matches = publics.get(name, [])
            elif module in ('WHOAMI', 'STORE') and name == 'dlgProc':
                matches = dialog_callback(db, module)
            else:
                matches = [db.symbol(i) for i in range(first, first+count)
                           if db.names[db.symbols[i][0]] == name]
            check(len(matches) == 1, f'Missing or ambiguous definition {name}')
            symbol = matches[0]
            address = start + offset
            check(symbol['segment'] == dgroup and symbol['value'] == address and
                  symbol['type'] == typename and db.types[symbol['type_id']][2] == size,
                  f'Incorrect DGROUP layout {name}')
            initial = data[seg][offset:offset+size]
            pointer = {}
            # All DGROUP loader records in this release are far pointers.
            records = [r for r in relocations if address-4 < r[2] < address+size]
            if name == '@Main@iniFileName':
                # NE internal pointer chains end with offset FFFF and selector zero.
                # Validate the loader record and the complete pointed-to text
                # before projecting the BC5 pointer to that chain terminator.
                check(len(records) == 1 and records[0][:4] == (3, 0, address, dgroup),
                      'Wrong iniFileName loader record')
                target = records[0][4]
                literal = data[seg][word(initial, 0):word(initial, 0)+len(INI_TEXT)]
                check(target + len(literal) <= length and
                      exe[base+target:base+target+len(literal)] == literal,
                      'Wrong iniFileName target')
                pointer = dict(literal_offset=target, literal_sha256=digest(literal))
                initial = struct.pack('<HH', 0xffff, 0)
            else:
                check(not records, f'Unexpected DGROUP relocation {name}')
            check(address+size <= length and len(initial) == size and
                  initial == exe[base+address:base+address+size],
                  f'Wrong DGROUP initializer {name}')
            fields[storage_symbol(name)] = (offset, allowed)
            if report is not None:
                report.append(dict(module=module, name=name, type=typename, size=size,
                                   segment=seg, offset=offset, dgroup_offset=address,
                                   sha256=digest(initial), **pointer))
                if name in MEMBER_NAMES:
                    report[-1]['object_symbol'] = MEMBER_NAMES[name]
            offset += size
    return fields


def scope_name(fn):
    if not fn['symbol'] and fn['module'] == 'USERMSG' and not fn['lines']:
        return MESSAGE_INIT
    return fn['symbol'].get('name')


def verify_message_startup(exe, publics, fn, entry):
    """Prove that the NE startup record points to the unnamed USERMSG scope."""
    ne = struct.unpack_from('<I', exe, 60)[0]
    dgroup = word(exe, ne+0x0e)
    segment = ne + word(exe, ne+0x22) + 8*(dgroup-1)
    base = word(exe, segment) << word(exe, ne+0x32)
    length = word(exe, segment+2) or 65536
    table = base + length
    # These runtime symbols mark the start of INITDATA on the CD.
    anchors = [publics.get(name, []) for name in ('__RealCvtVector', '__ScanTodVector')]
    check(all(len(rows) == 1 and rows[0]['segment'] == dgroup for rows in anchors),
          'Missing startup table anchors')
    offset = anchors[0][0]['value']
    check(offset == anchors[1][0]['value'] and offset + len(entry) <= length,
          'Invalid startup table anchors')
    records = [struct.unpack_from('<BBHHH', exe, table+2+8*i)
               for i in range(word(exe, table))]
    records = [r for r in records if offset-4 < r[2] < offset+len(entry)]
    check(records == [(3, 0, offset+2, fn['segment'], fn['offset'])],
          'Wrong USERMSG startup target')
    # TLINK replaces the local pointer with the end of its loader chain.
    linked = entry[:2] + struct.pack('<HH', 0xffff, 0)
    check(exe[base+offset:base+offset+len(entry)] == linked, 'Wrong USERMSG startup record')
    return dict(dgroup_offset=offset, priority=entry[1], size=len(entry), sha256=digest(linked))


# All three button states use the same 16 IDs. Continue and Timeout
# are the first two entries and the last two cases in source order.
def button_switch(first_line):
    lines = (48, 51, 4, 7, 10, 13, 16, 19, 22, 26, 29, 32, 35, 38, 41, 44)
    shifts = (-12, -13, 0, -12, -11, -10, -9, -8, -7, -7, -7, -7, -8, -9, -10, -11)
    cases = tuple((first_line + line, 0, delta) for line, delta in zip(lines, shifts))
    return 267, ((34, 0),), cases


# Each table follows its function in CODE. Counts include every slot,
# including cases that jump to a common body. The destination line is
# from the original debug records. The second number selects a particular
# JMP on that line. The last is the displacement in the new compilation.
SWITCHES = {
    # Drop's six radio buttons. BC5 emits a one-byte shorter dispatcher.
    '@GetDropChoice$quin8DropInfo': (843, ((122, 0),), (
        (1033, 0, -1), (1042, 0, -1), (1055, 0, -1),
        (1064, 0, -1), (1073, 0, -1), (1083, 0, -1))),
    '@Hunt@MoveBullet$qui': (
        636, ((320, 0),),
        ((982, 0, -5), (991, 0, -36), (1002, 0, -43), (1002, 0, -43), (1012, 0, -44))),
    # RNDEVENT.CPP. All 23 switch entries retain their CD destinations.
    '@CDeath@DoEvent$qv': (
        458, ((103, 0),),
        ((464, 0, 0), (467, 0, 0), (471, 0, 0), (475, 0, 0), (479, 0, 0))),
    '@CIndianHelp@DoEvent$qv': (
        231, ((112, 0),),
        ((922, 0, 0),) * 4 + ((927, 0, 0),) * 2 + ((932, 0, 0),) * 2 +
        ((938, 0, 0),) * 3 + ((944, 0, 0),) * 3),
    '@CThief@DoEvent$qv': (
        594, ((62, 0),),
        ((1226, 0, 0), (1236, 0, 0), (1240, 0, 0), (1244, 0, 0))),
    # LEGENDS.CPP. OK, Cancel, unused ID 302, Original and Remove.
    # The unused entry takes the jump after the Remove handler.
    '@LEGENDDLGPROC$QUIUSUSL': (
        360, ((96, 0),),
        ((308, 0, -14), (313, 0, 12), (333, 3, -11), (317, 0, -10), (324, 0, -11))),
    # TRVBOX.CPP. Event IDs 17-32, with the fallthrough display on line 554.
    '@TrottyOxClass@DisplayRandomEvent$quii': (
        231, ((32, 0),),
        ((542, 0, -13), (539, 0, -13), (536, 0, -13), (554, 0, -1),
         (554, 0, -1), (554, 0, -1), (545, 0, -13), (554, 0, -1),
         (549, 0, -1), (554, 0, -1), (554, 0, -1), (554, 0, -1),
         (554, 0, -1), (554, 0, -1), (549, 0, -1), (533, 0, 0))),
    # OREGON.CPP. The two SetMenus tables occur in reverse order.
    # The Hunt and Raft cases jump to the Willamette Valley block.
    '@MainWindow@ProcessEditMenu$quil': (
        126, ((44, 0),),
        ((1620, 0, -8), (1624, 0, -18), (1628, 0, -18), (1632, 0, -18), (1636, 0, -18))),
    '@MainWindow@ProcessFileMenu$quil': (
        665, ((28, 0),),
        ((1651, 0, -1), (1660, 0, 0), (1680, 0, -6), (1689, 0, -6), (1698, 0, -6),
         (1707, 0, -3))),
    '@MainWindow@ProcessGameMenu$quil': (
        296, ((31, 0),),
        ((1737, 0, -1), (1746, 0, -29), (1750, 0, -29), (1755, 0, -29), (1765, 0, -28),
         (1777, 0, -27))),
    '@MainWindow@ProcessHelpMenu$quil': (
        160, ((30, 0),),
        ((1798, 0, 0), (1801, 0, -8), (1805, 0, -7), (1810, 0, 1))),
    '@MainWindow@SetMenus$qui': (
        858, ((46, 4), (399, 0)),
        ((1947, 0, -10), (1947, 0, -10), (1962, 0, -15), (1962, 0, -15), (1861, 0, -1),
         (1861, 0, -1), (1871, 0, -6), (1883, 0, -6), (1883, 0, -6), (1883, 0, -6),
         (1894, 0, -17), (1894, 0, -17), (1925, -2, -17), (1925, -2, -17), (1904, 0, -17),
         (1925, 0, -17))),
    # Case 3 jumps to the default backdrop on the CD. BC5 uses its address directly.
    '@Hunt@Background$qv': (
        341, ((295, 0),), ((411, 0, 0), (414, 0, 0), (417, 0, 0), (423, -2, 0))),
    '@CSupplyList@CantCarry$qss': (
        237, ((30, 0),), tuple((line, 0, delta) for line, delta in
                               zip(range(228, 253, 4), (0, -5, -6, -9, -11, -13, -16)))),
    # The arrival journal groups 16 landmarks into two messages. BC5
    # shares the second call to FillInMessage where the CD shares the first.
    '@CLandmark@JounalEntry$qv': (
        138, ((91, 0),),
        tuple((113, 0, 0) if i in (1, 2, 7, 9, 12, 14) else (125, 0, -12)
              for i in range(1, 17))),
    # The eight goods, from ox to dollar. BC5 places every case five bytes earlier.
    '@SETUPTRADE$QSS': (
        795, ((425, 0),), tuple((line, 0, -5) for line in range(114, 143, 4))),
    '@TravelClass@DrawBtnDim$quiui': button_switch(867),
    '@TravelClass@DrawBtnDown$quiui': button_switch(926),
    '@TravelClass@DrawBtnUp$quiui': button_switch(985),
    '@SETUPRIVERCROSSING$QUIS': (
        721, ((113, 0),),
        ((58, 0, -3), (61, 0, -2), (68, 0, -25), (85, 0, -47), (111, 0, -26))),
    # River IDs 1 through 12. Eight unhandled IDs jump to the end of
    # the switch. Green River and Snake River share the same case.
    '@DoFord$qv': (
        401, ((95, 0),),
        tuple((line, 0, 0) for line in (256, 259, 279, 279, 279, 279,
                                       279, 279, 270, 279, 279, 270))),
    '@CUserGame@InitMonth$qs': (
        242, ((85, 0),),
        tuple((line, 0, 0) for line in (280, 286, 291, 296, 301, 306))),
    '@CUserGame@InitOccupation$qs': (
        147, ((34, 0),),
        ((342, 0, 0), (346, 0, 0), (346, 2, 0), (346, 4, 0),
         (346, 6, 0), (362, 0, 0), (366, 0, 0), (370, 0, 0))),
    # Two extra MOVs shift the second switch in UpdateWeather. BC5
    # emits the precipitation table before the storm table.
    '@CUserGame@UpdateWeather$qv': (
        536, ((84, 4), (338, 0)),
        ((549, 0, 4), (546, 0, 4), (543, 0, 4), (540, 0, 4),
         (508, 0, 0), (508, 0, 0), (508, 0, 0), (511, 0, 0), (508, 0, 0))),
}


def original_loader_site(name, site):
    """Map the call solely for NE loader lookup. Do not change its operand."""
    delta = 0
    for original, before, after in INSTRUCTION_SPANS[name]:
        start = original - delta
        if site + 4 <= start:
            break
        check(site-1 >= start + after, 'Loader reference overlaps a changed instruction')
        delta += before - after
    return site + delta


def verify_travel_switches(exe, db, fn, code, base, local):
    """Check the two independent switch tables after each TRAVEL handler."""
    name = scope_name(fn)
    if name == TRAVEL_DLG:
        # CTLCOLOR dispatches IDs 4201..4219 by index. The outer table
        # contains nineteen sorted Windows messages, then their destinations.
        end = 2697
        switches = (
            (1531, (), (2024, 2024, 2024, 2063, 2063, 2063, 2063, 2063, 2027,
                        2063, 2036, 2063, 2063, 2063, 2063, 2063, 2045, 2063, 2054),
             (-8,) * 19),
            (31, (2, 6, 15, 20, 25, 32, 43, 272, 273, 275, 953, 1124, 1125,
                  1127, 1130, 1131, 1132, 1143, 1149),
             (1979, 2099, 2073, 2009, 2013, 1993, 2082, 1970, 2105, 2088,
              1958, 2180, 2174, 2189, 2207, 2201, 2197, 2119, 2212),
             (-2, -7, -10, -6, -6, -3, -5, -3, -8, -6, 0, -4, -4, -4, -7, -7, -5, -3, -7)),
        )
    else:
        # Journal notifications, then button IDs and the journal control.
        end = 1660
        switches = (
            (1513, (0x100, 0x200, 0x402, 0x501), (2494, 2500, 2506, 2503), (0, 0, 11, 8)),
            (110, (*range(4050, 4066), 4350),
             (2483, 2488, 2342, 2352, 2365, 2374, 2374, 2374, 2384, 2393, 2403,
              2414, 2426, 2426, 2426, 2436, 2492), (-4, 0) + (-4,) * 14 + (0,)),
        )
    size = TRAVEL_TABLE_BYTES[name]
    start, offset = fn['offset'], fn['offset'] + fn['size']
    segment, length = db.segments[26]
    check(fn['segment'] == 26 and len(code) == end + size and offset + size <= length and
          fn['file_offset'] == segment + start, 'Invalid TRAVEL table extent')
    original = exe[segment+offset:segment+offset+size]
    linked = bytearray()
    pointers = {site: target-base for site, kind, target in local if kind == 'code_offset'}
    check(len(pointers) == sum(kind == 'code_offset' for _, kind, _ in local) and
          all(site < end or kind == 'code_offset' for site, kind, _ in local),
          'Invalid TRAVEL table fixup')
    lines = {row['line']: row['offset'] for row in fn['lines']}
    for site, keys, cases, shifts in switches:
        count = len(cases)
        check(count == len(shifts) and pointers.pop(site, None) == end + len(linked),
              'Wrong TRAVEL dispatcher target')
        if keys:
            table = struct.pack(f'<{count}H', *keys)
            pos = len(linked)
            check(code[site-4:site] == struct.pack('<BHB', 0xb9, count, 0xbb) and
                  code[end+pos:end+pos+len(table)] == original[pos:pos+len(table)] == table,
                  'Wrong TRAVEL switch keys')
            linked.extend(table)
        else:
            check(code[site-3:site] == b'\x2e\xff\xa7', 'Wrong TRAVEL indexed switch')
        for line, shift in zip(cases, shifts):
            pos = len(linked)
            dest = pointers.pop(end+pos, None)
            check(line in lines and word(original, pos) == lines[line] and
                  start <= lines[line] < offset and dest == lines[line] - start + shift and
                  0 <= dest < end, 'Wrong TRAVEL case destination')
            linked.extend(struct.pack('<H', start+dest))
    check(not pointers and len(linked) == size, 'Unexpected TRAVEL switch reference')
    body = [(site, kind, target-base if kind == 'code_offset' else target)
            for site, kind, target in local if site < end]
    return code[:end], body, compare(name + ' switch tables', original, linked)


def verify_store_switches(exe, db, fn, code, base, local):
    """Validate each sorted key and each handler in the three STORE tables."""
    name = scope_name(fn)
    if name == STORE_PROC:
        offset, size, end = 0, 1430, 1399
        # WM_COMMAND appears first in the table area, then the dialog messages.
        tables = (
            (1100, (301, 305, 313, *range(1540, 1547)),
             ((237, 1223), (249, 1289), (228, 1166)) + ((217, 1122),) * 7),
            (31, (2, 15, 20, 25, 32, 43, 272, 273, 1124, 1125, 1129),
             ((90, 128), (143, 565), (100, 362), (118, 419), (103, 365),
              (158, 737), (81, 53), (209, 1093)) + ((260, 1350),) * 3),
        )
    else:
        offset, size, end = 0x201a, 1726, 1694
        tables = (
            (31, (2, 20, 25, 32, 43, 272, 273, 1124, 1125, 1129),
             ((827, 791), (847, 1010), (861, 1119), (834, 968), (870, 1170),
              (780, 53), (906, 1565), (931, 1657), (931, 1657), (925, 1642))),
        )
    width = STORE_TABLE_BYTES[name]
    start, length = db.segments[16]
    check(fn['segment'] == 16 and fn['offset'] == offset and fn['size'] == size and
          start + offset == fn['file_offset'] and offset + size + width <= length and
          len(code) == end + width, 'Unexpected store dialog layout')
    targets = {site: target-base for site, kind, target in local if kind == 'code_offset'}
    check(len(targets) == sum(kind == 'code_offset' for _, kind, _ in local) and
          all(site < end or kind == 'code_offset' for site, kind, _ in local),
          'Invalid store table fixup')
    pos = fn['file_offset'] + size
    original = exe[pos:pos+width]
    lines = {row['line']: row['offset'] for row in fn['lines'] if row['source'] == 'STORE.CPP'}
    linked = bytearray()
    for site, keys, cases in tables:
        at, count = len(linked), len(keys)
        check(count == len(cases) and targets.pop(site, None) == end + at and
              code[site-4:site] == struct.pack('<BHB', 0xb9, count, 0xbb) and
              code[site+18:site+22] == bytes([0x2e, 0xff, 0x67, 2*count]),
              'Invalid store dispatcher')
        block = struct.pack(f'<{count}H', *keys)
        check(original[at:at+2*count] == code[end+at:end+at+2*count] == block,
              'Wrong store switch key')
        linked.extend(block)
        for line, target in cases:
            at = len(linked)
            check(word(original, at) == lines.get(line) and
                  targets.pop(end + at, None) == target, 'Wrong store handler')
            linked.extend(struct.pack('<H', offset + target))
    check(not targets and len(linked) == width, 'Unexpected store switch fixup')
    body = [(site, kind, target-base if kind == 'code_offset' else target)
            for site, kind, target in local if site < end]
    return code[:end], body, compare(name + ' switch tables', original, linked)


def verify_title_trade_switch(exe, db, fn, code, base, local):
    # Sorted message keys followed by their handler addresses. Pair each
    # original source line with its destination in the compiled dialog.
    name = scope_name(fn)
    if name == TITLE_PROC:
        segment, operand, dialog, width = 12, 37, 'title', TITLE_TABLE_BYTES
        offset, size, end = 0, 1327, 1247
        keys = (2, 15, 20, 25, 32, 43, 272, 273, 275, 513, 953, 1125, 1127, 1130, 1131)
        cases = ((61, 103), (89, 343), (86, 341), (111, 460), (72, 299),
                 (121, 524), (52, 59), (169, 869), (154, 777), (164, 837),
                 (99, 428), (207, 1062), (218, 1119), (197, 1008), (190, 986))
    else:
        segment, operand, dialog, width = 20, 31, 'trade', TRADE_TABLE_BYTES[name]
    if name == TRADE_DUDE:
        offset, size, end = 0, 2070, 2023
        keys = (2, 15, 20, 25, 32, 43, 272, 273)
        cases = ((124, 1018), (165, 1434), (145, 1288), (152, 1341),
                 (131, 1244), (179, 1575), (59, 53), (230, 1931))
    elif name == TRADE_PROC:
        offset, size, end = 0x836, 1051, 1013
        keys = (2, 20, 25, 32, 43, 272, 273)
        cases = ((271, 110), (293, 310), (306, 413), (278, 254),
                 (331, 552), (263, 53), (374, 836))
    count = len(keys)
    start, length = db.segments[segment]
    check(fn['segment'] == segment and fn['offset'] == offset and fn['size'] == size and
          start + offset == fn['file_offset'] and offset + size + width <= length and
          len(code) == end + width and len(cases) == count and width == 4*count,
          f'Unexpected {dialog} dialog layout')
    targets = {site: target-base for site, kind, target in local if kind == 'code_offset'}
    check(targets.keys() == {operand, *range(end+2*count, end+width, 2)} and
          sum(kind == 'code_offset' for _, kind, _ in local) == count+1 and
          all(site < end or kind == 'code_offset' for site, kind, _ in local) and
          code[operand-4:operand] == struct.pack('<BHB', 0xb9, count, 0xbb) and targets[operand] == end and
          code[operand+18:operand+22] == bytes([0x2e, 0xff, 0x67, 2*count]), f'Invalid {dialog} dispatcher')
    table = fn['file_offset'] + size
    original = exe[table:table+width]
    linked = bytearray(struct.pack(f'<{count}H', *keys))
    check(original[:2*count] == code[end:end+2*count] == linked, f'Wrong {dialog} message')
    lines = {row['line']: row['offset'] for row in fn['lines']}
    for line, target in cases:
        at = len(linked)
        check(word(original, at) == lines.get(line) and targets[end+at] == target,
              f'Wrong {dialog} handler')
        linked.extend(struct.pack('<H', offset + target))
    body = [(site, kind, targets[site] if kind == 'code_offset' else ref)
            for site, kind, ref in local if site < end]
    return code[:end], body, compare(name + ' switch table', original, linked)


DIALOG_TABLES = {
    '@HUNTDLGPROC$QUIUIUIL': (
        28, 0x3d49, 1544, 1433, 31,
        (2, 15, 20, 25, 32, 43, 132, 272, 273, 513, 516, 519, 1124, 1125, 1126, 1127, 1139),
        ((1271, 108), (1343, 586), (1332, 521), (1338, 562), (1311, 374), (1388, 1017),
         (1292, 224), (1263, 53), (1359, 760), (1324, 464), (1324, 464), (1324, 464),
         (1279, 164), (1279, 164), (1286, 199), (1286, 199), (1422, 1270))),
    # Segment, original scope, emitted end, table operand, messages,
    # and pairs of original handler line and emitted offset.
    '@DROPDLGPROC$QUIUSUSL': (
        21, 0x1bfb, 1080, 1051, 31, (2, 15, 20, 25, 32, 43, 272, 273),
        ((750, 98), (782, 338), (773, 286), (794, 450),
         (759, 242), (816, 589), (744, 53), (845, 889))),
    '@OTMSGBOXPROC$QUIUSUSL': (
        8, 0x615, 1865, 1842, 34, (2, 15, 20, 25, 43, 272, 273),
        ((335, 1041), (354, 1299), (340, 1199), (347, 1258),
         (369, 1407), (248, 56), (418, 1754))),
}


def verify_gendlg_switch(exe, db, fn, code, base, local):
    segment, offset, size, end, operand, keys, handlers = DIALOG_TABLES[scope_name(fn)]
    width = 2 * len(keys)
    start, length = db.segments[segment]
    check(fn['segment'] == segment and fn['offset'] == offset and fn['size'] == size and
          fn['file_offset'] == start + offset and offset + size + 2*width <= length and
          len(code) == end + 2*width, 'Unexpected dialog layout')
    targets = {site: dest for site, kind, dest in local if kind == 'code_offset'}
    check(targets.keys() == {operand, *range(end+width, end+2*width, 2)} and
          sum(kind == 'code_offset' for _, kind, _ in local) == len(keys)+1 and
          all(site < end or kind == 'code_offset' for site, kind, _ in local) and
          code[operand-4:operand] == bytes([0xb9, len(keys), 0, 0xbb]) and
          targets[operand] == base + end and
          code[operand+18:operand+22] == bytes([0x2e, 0xff, 0x67, width]),
          'Invalid dialog dispatcher')
    table = fn['file_offset'] + size
    original = exe[table:table+2*width]
    linked = bytearray(struct.pack(f'<{len(keys)}H', *keys))
    check(original[:width] == code[end:end+width] == linked, 'Wrong dialog message')
    lines = {row['line']: row['offset'] for row in fn['lines'] if row['source'] == fn['module'] + '.CPP'}
    for i, (line, target) in enumerate(handlers):
        at = width + 2*i
        check(word(original, at) == lines.get(line) and targets[end+at] == base + target,
              'Wrong dialog handler')
        linked.extend(struct.pack('<H', offset + target))
    # resolve_function projects the table operand relative to the start of its function.
    body_refs = [(site, kind, value-base if kind == 'code_offset' else value)
                 for site, kind, value in local if site < end]
    return code[:end], body_refs, compare(scope_name(fn) + ' switch table', original, linked)


# Button dispatches precede the window message table. Entries are in
# physical order, beginning with WM_COMMAND, then the redraw paths.
# Each tuple contains the CD and object operand sites, optional search
# keys, source lines from the debug records and BC5 handler offsets.
DATE_CONTROLS = (301, 306, 307, 1410, 1411, 1412, 1413, 1414, 1415)


def guide_slots(ok, play, stop, contents, prev, next_page, skip):
    """The four indexed jumps in GB.CPP cover control IDs 300 through 316."""
    return (ok, skip, skip, skip, skip, skip, play, stop, skip, skip, contents,
            skip, skip, skip, skip, prev, next_page)


# In TRVDLG.CPP the message tables and optional button tables follow
# each procedure in the same segment. Handler lines use absolute offsets.
TRV_DIALOG_OFFSETS = {
    TALK_PROC: 0x3b3d, METHOD_PROC: 0x5104, METHOD_HELP: 0x5cf1,
    ROUTE_PROC: 0, STATUS_PROC: 0x064b, REST_PROC: 0x15a9,
    RATIONS_PROC: 0x2b33, PACE_PROC: 0x3338, EVENT_PROC: 0x442b,
}
RATIONS_BUTTONS = (301, 4055, 4056, 4057)
PACE_BUTTONS = (301, 4062, 4063, 4064)
EVENT_BUTTONS = (300, 308, 309, 314)
METHOD_BUTTONS = (301, 305, 4456, 4457, 4458, 4459, 4460)
SETUP_SWITCHES = {
    ABOUT_PROC: (3, 2455, 2419, 44, (
        (31, 31, (2, 15, 20, 25, 43, 272, 273, 275, 953, 1124, 1126),
         (160, 241, 222, 230, 258, 79, 291, 181, 56, 165, 172),
         (1174, 1884, 1760, 1813, 2077, 150, 2280, 1348, 53, 1250, 1283)),
    )),
    GUIDE_PROC: (22, 2999, 2966, 184, (
        (2421, 2388, (), guide_slots(351, 283, 295, 299, 319, 335, 354),
         guide_slots(2919, 2390, 2516, 2538, 2690, 2798, 2948)),
        (2269, 2237, (), guide_slots(272, 266, 269, 263, 257, 260, 276),
         guide_slots(2334, 2296, 2315, 2277, 2239, 2258, 2365)),
        (2119, 2088, (), guide_slots(250, 244, 247, 241, 235, 238, 253),
         guide_slots(2185, 2147, 2166, 2128, 2090, 2109, 2216)),
        (1955, 1927, (), guide_slots(227, 221, 224, 218, 212, 215, 230),
         guide_slots(2024, 1986, 2005, 1967, 1929, 1948, 2055)),
        (31, 31, (2, 6, 15, 20, 25, 32, 43, 272, 273, 953, 1124, 1126),
         (135, 157, 194, 176, 183, 144, 204, 66, 281, 63, 166, 171),
         (1184, 1551, 1754, 1630, 1683, 1507, 1835, 56, 2370, 53, 1592, 1614)),
    )),
    GUIDE_INDEX_PROC: (22, 1421, 1399, 32, (
        (31, 31, (2, 15, 20, 25, 43, 272, 273, 953), (446, 470, 452, 459, 480, 400, 522, 397),
         (731, 971, 847, 900, 1052, 56, 1336, 53)),
    )),
    WILL_VALL_PROC: (31, 1322, 1290, 40, (
        (31, 31, (2, 15, 20, 25, 32, 43, 272, 273, 1125, 1131),
         (90, 126, 114, 118, 101, 149, 47, 182, 196, 189),
         (514, 734, 680, 683, 636, 993, 53, 1196, 1253, 1231)),
    )),
    TALK_PROC: (21, 2250, 2205, 36, (
        (32, 32, (2, 15, 20, 25, 32, 43, 272, 273, 953),
         (1648, 1689, 1671, 1678, 1657, 1705, 1583, 1755, 1580),
         (1074, 1468, 1344, 1397, 1300, 1646, 57, 2002, 54)),
    )),
    METHOD_PROC: (21, 2909, 2872, 144, (
        (2722, 2688, METHOD_BUTTONS, (2430, 2424, 2401, 2405, 2409, 2413, 2417),
         (2834, 2778, 2710, 2723, 2736, 2749, 2762)),
        (2520, 2495, METHOD_BUTTONS, (2389, 2386, 2371, 2374, 2377, 2380, 2383),
         (2631, 2612, 2517, 2536, 2555, 2574, 2593)),
        (2343, 2318, METHOD_BUTTONS, (2364, 2361, 2346, 2349, 2352, 2355, 2358),
         (2454, 2435, 2340, 2359, 2378, 2397, 2416)),
        (2152, 2129, METHOD_BUTTONS, (2337, 2334, 2319, 2322, 2325, 2328, 2331),
         (2265, 2246, 2151, 2170, 2189, 2208, 2227)),
        (32, 32, (2, 15, 20, 25, 32, 43, 272, 273),
         (2260, 2290, 2281, 2302, 2267, 2311, 2200, 2398),
         (1465, 1883, 1831, 1997, 1787, 2048, 54, 2667)),
    )),
    METHOD_HELP: (21, 1111, 1087, 32, (
        (31, 31, (2, 15, 20, 25, 32, 43, 272, 273),
         (2489, 2519, 2510, 2531, 2496, 2540, 2456, 2573),
         (514, 685, 633, 797, 590, 848, 53, 1051)),
    )),
    ROUTE_PROC: (21, 1579, 1546, 32, (
        (31, 31, (2, 15, 20, 25, 32, 43, 272, 273),
         (101, 139, 122, 129, 108, 152, 60, 185),
         (700, 968, 864, 917, 820, 1080, 53, 1333)),
    )),
    STATUS_PROC: (21, 790, 774, 36, (
        (31, 31, (2, 15, 20, 25, 32, 43, 272, 273, 1150),
         (242, 275, 266, 287, 252, 305, 234, 332, 328),
         (101, 307, 255, 419, 211, 543, 53, 740, 730)),
    )),
    REST_PROC: (21, 1586, 1552, 32, (
        (31, 31, (2, 15, 20, 25, 32, 43, 272, 273),
         (612, 646, 637, 658, 623, 669, 566, 698),
         (669, 939, 887, 1051, 843, 1121, 53, 1421)),
    )),
    RATIONS_PROC: (21, 1957, 1923, 96, (
        (1856, 1825, RATIONS_BUTTONS, (1325, 1313, 1317, 1321),
         (1885, 1846, 1859, 1872)),
        (1713, 1690, RATIONS_BUTTONS, (1301, 1292, 1295, 1298),
         (1768, 1711, 1730, 1749)),
        (1595, 1572, RATIONS_BUTTONS, (1285, 1276, 1279, 1282),
         (1650, 1593, 1612, 1631)),
        (1465, 1443, RATIONS_BUTTONS, (1268, 1259, 1262, 1265),
         (1521, 1464, 1483, 1502)),
        (31, 31, (2, 15, 20, 25, 32, 43, 272, 273),
         (1192, 1224, 1215, 1236, 1201, 1251, 1146, 1310),
         (834, 1160, 1108, 1272, 1064, 1364, 53, 1804)),
    )),
    PACE_PROC: (21, 1957, 1923, 96, (
        (1856, 1825, PACE_BUTTONS, (1538, 1526, 1530, 1534),
         (1885, 1846, 1859, 1872)),
        (1713, 1690, PACE_BUTTONS, (1514, 1505, 1508, 1511),
         (1768, 1711, 1730, 1749)),
        (1595, 1572, PACE_BUTTONS, (1498, 1489, 1492, 1495),
         (1650, 1593, 1612, 1631)),
        (1465, 1443, PACE_BUTTONS, (1481, 1472, 1475, 1478),
         (1521, 1464, 1483, 1502)),
        (31, 31, (2, 15, 20, 25, 32, 43, 272, 273),
         (1405, 1437, 1428, 1449, 1414, 1464, 1359, 1523),
         (834, 1160, 1108, 1272, 1064, 1364, 53, 1804)),
    )),
    EVENT_PROC: (21, 1282, 1264, 100, (
        (1111, 1095, EVENT_BUTTONS, (1960, 1952, 1956, 1968),
         (1141, 1117, 1125, 1183)),
        (990, 974, EVENT_BUTTONS, (1938, 1932, 1935, 1941),
         (1033, 995, 1014, 1052)),
        (872, 856, EVENT_BUTTONS, (1922, 1916, 1919, 1925),
         (915, 877, 896, 934)),
        (742, 727, EVENT_BUTTONS, (1905, 1899, 1902, 1908),
         (786, 748, 767, 805)),
        (31, 31, (2, 15, 20, 25, 32, 43, 272, 273, 953),
         (1828, 1882, 1864, 1871, 1850, 1891, 1822, 1950, 1819),
         (92, 585, 461, 514, 417, 648, 55, 1088, 53)),
    )),
    INTRO_PROC: (2, 1889, 1862, 28, (
        (31, 31, (2, 15, 20, 25, 43, 272, 273), (91, 115, 97, 104, 126, 40, 176),
         (833, 1115, 991, 1044, 1202, 53, 1558)),
    )),
    WELCOME_PROC: (13, 1168, 1140, 108, (
        (1038, 1012, (), (193, 188, 196, 196, 196, 196, 178, 184),
         (1067, 1055, 1101, 1101, 1101, 1101, 1014, 1041)),
        (928, 901, (), (163, 166, 170, 170, 170, 170, 157, 160),
         (941, 960, 991, 991, 991, 991, 903, 922)),
        (820, 793, (), (147, 150, 153, 153, 153, 153, 141, 144),
         (833, 852, 883, 883, 883, 883, 795, 814)),
        (700, 674, (), (130, 133, 136, 136, 136, 136, 124, 127),
         (714, 733, 764, 764, 764, 764, 676, 695)),
        (31, 31, (2, 15, 20, 25, 32, 43, 272, 273, 953, 1125, 1129),
         (64, 91, 85, 108, 72, 116, 53, 175, 59, 201, 59),
         (84, 367, 364, 535, 320, 586, 53, 996, 69, 1104, 69)),
    )),
    START_DATE_PROC: (15, 1758, 1723, 184, (
        (1584, 1551, DATE_CONTROLS, (261, 251, 257, 245, 245, 245, 245, 245, 245),
         (1672, 1631, 1658, 1572, 1572, 1572, 1572, 1572, 1572)),
        (1364, 1332, DATE_CONTROLS, (229, 205, 208, 211, 214, 217, 220, 223, 226),
         (1508, 1354, 1374, 1394, 1413, 1432, 1451, 1470, 1489)),
        (1145, 1115, DATE_CONTROLS, (198, 174, 177, 180, 183, 186, 189, 192, 195),
         (1291, 1137, 1157, 1177, 1196, 1215, 1234, 1253, 1272)),
        (913, 886, DATE_CONTROLS, (166, 142, 145, 148, 151, 154, 157, 160, 163),
         (1062, 908, 928, 948, 967, 986, 1005, 1024, 1043)),
        (31, 31, (2, 15, 20, 25, 32, 43, 272, 273, 1125, 1129),
         (82, 111, 107, 126, 89, 134, 74, 238, 268, 102),
         (102, 604, 601, 754, 532, 805, 53, 1544, 1687, 586)),
    )),
}


def verify_setup_switches(exe, db, fn, code, base, local):
    name = scope_name(fn)
    segment, size, end, width, tables = SETUP_SWITCHES[name]
    start, length = db.segments[segment]
    offset = TRV_DIALOG_OFFSETS.get(name, 0)
    # BC5 emits these callbacks together, with no inter-object alignment.
    obj_offset = {STATUS_PROC: 1578, REST_PROC: 5484, RATIONS_PROC: 10928,
                  PACE_PROC: 12947, TALK_PROC: 14966}.get(name, 0)
    if name == GUIDE_INDEX_PROC:
        offset, obj_offset = 0xd2c, 3339
    start += offset
    check(fn['segment'] == segment and fn['offset'] == offset and fn['file_offset'] == start and
          fn['size'] == size and offset + size + width <= length and base == obj_offset and len(code) == end+width,
          'Unexpected setup dialog layout')
    lines = {r['line']: r['offset'] for r in fn['lines'] if r['source'] == fn['module']+'.CPP'}
    targets = {site: addr for site, kind, addr in local if kind == 'code_offset'}
    check(len(targets) == sum(kind == 'code_offset' for _, kind, _ in local) and
          all(site < end or kind == 'code_offset' for site, kind, _ in local),
          'Invalid setup table fixups')
    old = exe[start:start+size]
    original = exe[start+size:start+size+width]
    linked = bytearray()
    for cd_site, site, keys, source_lines, handlers in tables:
        at = len(linked)
        check(word(old, cd_site) == offset+size+at and targets.pop(site, None) == base+end+at and
              len(source_lines) == len(handlers), 'Invalid setup table address')
        if keys:
            count = len(keys)
            prefix = struct.pack('<BHB', 0xb9, count, 0xbb)
            dispatch = bytes([0x2e, 0xff, 0x67, 2*count])
            check(count == len(handlers) and old[cd_site-4:cd_site] == code[site-4:site] == prefix and
                  all(body[pos+17:pos+21] == dispatch or body[pos+18:pos+22] == dispatch
                      for body, pos in ((old, cd_site), (code, site))), 'Invalid setup key search')
            key_bytes = struct.pack(f'<{count}H', *keys)
            check(original[at:at+2*count] == code[end+at:end+at+2*count] == key_bytes,
                  'Wrong setup message or control')
            linked.extend(key_bytes)
        elif name == GUIDE_PROC:
            # Both subtract BTN_OK and range-check before indexing the table.
            # The CD doubles BX with SHL, BC5 with ADD.
            check(len(handlers) == 17 and
                  old[cd_site-17:cd_site-7] == b'\x81\xeb\x2c\x01\x83\xfb\x10\x76\x03\xe9' and
                  code[site-16:site-7] == b'\x81\xeb\x2c\x01\x83\xfb\x10\x0f\x87' and
                  old[cd_site-5:cd_site] == b'\xd1\xe3\x2e\xff\xa7' and
                  code[site-5:site] == b'\x03\xdb\x2e\xff\xa7', 'Invalid Guide Book button dispatch')
        else:
            # Welcome indexes eight consecutive slots starting at BTN_OK.
            check(len(handlers) == 8 and code[site-3:site] == old[cd_site-3:cd_site] == b'\x2e\xff\xa7'
                  and code[site-14:site-7] == old[cd_site-14:cd_site-7] == b'\x81\xeb\x2c\x01\x83\xfb\x07',
                  'Invalid setup button dispatch')
        for line, dest in zip(source_lines, handlers):
            at = len(linked)
            target = lines.get(line)
            if (name, line) in ((WELCOME_PROC, 196), (GUIDE_PROC, 354)):
                # Unused command slots skip the final button's JMP.
                check(target is not None and old[target:target+2] == b'\xeb\x00',
                      'Unexpected dialog command fallthrough')
                target += 2
            check(target is not None and word(original, at) == target and 0 <= dest < end and
                  targets.pop(end+at, None) == base+dest, 'Wrong setup handler')
            linked.extend(struct.pack('<H', offset+dest))
    check(len(linked) == width and not targets, 'Incomplete setup tables')
    body_refs = [(site, kind, value-base if kind == 'code_offset' else value)
                 for site, kind, value in local if site < end]
    return (code[:end], body_refs,
            compare(name + ' switch tables', original, linked))


def verify_party_switch(exe, db, fn, code, base, local):
    """Match each window or dialog message with the original handler line."""
    name = scope_name(fn)
    segment, source, dialog = ((30, 'DEATH.CPP', 'death') if name in (DEATH_PROC, EPITAPH_PROC)
                               else (14, 'WHOAMI.CPP', 'party'))
    keys = (2, 15, 20, 25, 32, 43, 272, 273)
    if name == RAFT_PROC:
        segment, source, dialog = 29, 'RAFTING.CPP', 'rafting'
        keys = (2, 15, 20, 32, 272, 273, 512, 953, 1124, 1125, 1126, 1127, 1141)
        handlers = ((517, 94), (579, 431), (571, 384), (523, 139), (510, 53), (604, 760),
                    (543, 218), (536, 182), (549, 245), (549, 245), (558, 293), (558, 293),
                    (611, 762))
        offset, size, end, operand = 0x17c2, 938, 869, 31
    elif name == LOCAL_WND_PROC:
        segment, source, dialog = 34, 'OREGON.CPP', 'main window'
        keys = (1, 2, 5, 15, 17, 20, 28, 32, 273, 274, 275, 287, 783, 785,
                1133, 1134, 1135, 1136, 1137, 1138, 1139, 1140, 1141, 1142,
                1144, 1145, 1147, 1148, 1149)
        handlers = ((1072, 50), (1075, 53), (1134, 433), (1129, 416), (1091, 190),
                    (1098, 214), (1117, 321), (1172, 721), (1209, 966), (1199, 885),
                    (1155, 588), (1185, 780), (1106, 235), (1101, 217), (1220, 1086),
                    (1236, 1213), (1256, 1354), (1268, 1455), (1279, 1516), (1291, 1604),
                    (1303, 1672), (1318, 1798), (1353, 2193), (1367, 2298), (1374, 2353),
                    (1379, 2372), (1384, 2393), (1395, 2454), (1406, 2538))
        offset, size, end, operand = 0x185c, 2666, 2668, 28
    elif name == DEATH_PROC:
        keys += (1125,)
        handlers = ((126, 951), (166, 1273), (150, 1199), (153, 1202), (137, 1155),
                    (183, 1468), (58, 53), (234, 1824), (258, 1956))
        offset, size, end, operand = 0, 2035, 1997, 31
    elif name == EPITAPH_PROC:
        handlers = ((337, 866), (378, 1133), (355, 1025), (358, 1027),
                    (342, 982), (394, 1298), (284, 54), (436, 1582))
        offset, size, end, operand = 0x817, 1742, 1714, 32
    elif name == WHO_AM_I:
        keys += (1126, 1127)
        handlers = ((65, 67), (104, 423), (88, 351), (92, 353), (75, 297),
                    (112, 485), (60, 53), (162, 841), (204, 1139), (204, 1139))
        offset, size, end, operand = 0, 1258, 1235, 31
    else:
        handlers = ((492, 1083), (531, 1351), (511, 1224), (515, 1227),
                    (498, 1176), (546, 1491), (414, 50), (569, 1681))
        offset, size, end, operand = 0xbb8, 1746, 1721, 28
    width = 2 * len(keys)
    start, length = db.segments[segment]
    check(fn['segment'] == segment and fn['offset'] == offset and fn['size'] == size and
          fn['file_offset'] == start + offset and offset + size + 2*width <= length and
          len(code) == end + 2*width, f'Unexpected {dialog} dialog layout')
    targets = {site: dest for site, kind, dest in local if kind == 'code_offset'}
    check(targets.keys() == {operand, *range(end+width, end+2*width, 2)} and
          sum(kind == 'code_offset' for _, kind, _ in local) == len(keys)+1 and
          all(site < end or kind == 'code_offset' for site, kind, _ in local) and
          code[operand-4:operand] == bytes([0xb9, len(keys), 0, 0xbb]) and
          targets[operand] == base + end and
          code[operand+18:operand+22] == bytes([0x2e, 0xff, 0x67, width]),
          f'Invalid {dialog} dispatcher')
    table = fn['file_offset'] + size
    original = exe[table:table+2*width]
    linked = bytearray(struct.pack(f'<{len(keys)}H', *keys))
    check(original[:width] == code[end:end+width] == linked, f'Wrong {dialog} message')
    lines = {row['line']: row['offset'] for row in fn['lines'] if row['source'] == source}
    for i, (line, target) in enumerate(handlers):
        at = width + 2*i
        check(word(original, at) == lines.get(line) and targets[end+at] == base + target,
              f'Wrong {dialog} handler')
        linked.extend(struct.pack('<H', offset + target))
    # resolve_function projects the table operand relative to the start of its function.
    body_refs = [(site, kind, value-base if kind == 'code_offset' else value)
                 for site, kind, value in local if site < end]
    return code[:end], body_refs, compare(scope_name(fn) + ' switch table', original, linked)


def verify_results_switch(exe, db, fn, code, base, local):
    # The seven message IDs and seven handlers follow the debug scope,
    # immediately before PaintHuntResultsDlg in the original segment.
    end, size = 916, fn['size']
    start, length = db.segments[34]
    offset = fn['offset']
    check(fn['segment'] == 34 and base == 0x325 and offset == 0x323 and size == 916 and
          start + offset == fn['file_offset'] and offset + size + 28 <= length and
          len(code) == end+28, 'Unexpected results dialog layout')
    targets = {site: target for site, kind, target in local if kind == 'code_offset'}
    check(targets.keys() == {31, *range(end+14, end+28, 2)} and
          sum(kind == 'code_offset' for _, kind, _ in local) == 8 and
          all(site < end or kind == 'code_offset' for site, kind, _ in local) and
          code[27:31] == b'\xb9\x07\x00\xbb' and targets[31] == base + end and
          code[49:53] == b'\x2e\xff\x67\x0e', 'Invalid results dispatcher')
    table = fn['file_offset'] + size
    original = exe[table:table+28]
    keys = struct.pack('<7H', 2, 15, 20, 25, 43, 272, 273)
    check(original[:14] == code[end:end+14] == keys, 'Wrong results message')
    lines = {row['line']: row['offset'] for row in fn['lines']}
    linked = bytearray(keys)
    # DESTROY, PAINT, ERASEBKGND, CTLCOLOR, DRAWITEM, INITDIALOG, COMMAND.
    for i, (line, target) in enumerate(((354, 441), (374, 626), (367, 570), (359, 518),
                                       (379, 666), (324, 53), (411, 875))):
        at = 14 + i*2
        check(word(original, at) == lines.get(line) and targets[end+at] == base + target,
              'Wrong results handler')
        linked.extend(struct.pack('<H', offset + target))
    references = [(site, kind, target - base if kind == 'code_offset' else target)
                  for site, kind, target in local if site < end]
    return (code[:end], references,
            compare('HuntResultsDlgProc switch table', original, linked))


def verify_score_switch(exe, db, fn, code, base, local):
    """The sparse WM_* table has eight keys, then eight code offsets."""
    end, size = 966, fn['size']
    start, length = db.segments[fn['segment']]
    check(base == fn['offset'] == 0 and len(code) == end+32 and size == 999 and
          start == fn['file_offset'] and length == size+32+3585,
          'Unexpected SCORE segment layout')
    targets = {site: target for site, kind, target in local if kind == 'code_offset'}
    check(targets.keys() == {31, *range(end+16, end+32, 2)} and
          sum(kind == 'code_offset' for _, kind, _ in local) == 9 and
          all(site < end or kind == 'code_offset' for site, kind, _ in local) and
          code[27:31] == b'\xb9\x08\x00\xbb' and targets[31] == end and
          code[49:53] == b'\x2e\xff\x67\x10', 'Invalid SCORE dispatcher')
    original = exe[start+size:start+size+32]
    keys = struct.pack('<8H', 2, 15, 20, 25, 32, 43, 272, 273)
    check(original[:16] == code[end:end+16] == keys, 'Wrong SCORE message')
    lines = {row['line']: row['offset'] for row in fn['lines']}
    # DESTROY, PAINT, ERASEBKGND, CTLCOLOR, SETCURSOR, DRAWITEM, INITDIALOG, COMMAND.
    for i, (line, offset) in enumerate(((53, 92), (96, 347), (71, 232), (75, 235),
                                       (58, 188), (127, 714), (46, 53), (160, 917))):
        at = 16 + i*2
        check(word(original, at) == lines.get(line) and targets[end+at] == offset,
              'Wrong SCORE handler')
    return (code[:end], [ref for ref in local if ref[0] < end],
            compare('ScoreDlgProc switch table', original, code[end:]))


def verify_message_switch(exe, db, fn, code, base, local):
    """Check the sorted token values and every destination after FillInMessage."""
    end, start, size = 784, fn['offset'], fn['size']
    pos, width = fn['file_offset'] + size, 4 * len(MESSAGE_TOKENS)
    offset, length = db.segments[fn['segment']]
    check(len(code) == end + width and pos == offset + start + size and
          start + size + width <= length, 'Invalid message switch extent')
    # The count and the table base precede the linear lookup. The indirect
    # jump uses the same index in the second half of the table.
    refs = {site: value - base for site, kind, value in local if kind == 'code_offset'}
    keys = struct.pack('<13H', *map(ord, MESSAGE_TOKENS))
    check(code[277:281] == bytes.fromhex('b90d00bb') and refs.get(281) == end and
          code[299:303] == bytes.fromhex('2eff671a') and
          refs.keys() == {281, *range(end + len(keys), len(code), 2)} and
          len(refs) == sum(kind == 'code_offset' for _, kind, _ in local) and
          all(site < end or kind == 'code_offset' for site, kind, _ in local),
          'Invalid message switch dispatcher')
    original = exe[pos:pos+width]
    check(code[end:end+len(keys)] == original[:len(keys)] == keys, 'Wrong message tokens')
    lines = {row['line']: row['offset'] - start for row in fn['lines']}
    cases = ((396, 0), (433, 7), (421, -1), (436, 8), (406, -1), (424, -1),
             (427, -1), (415, 1), (409, -2), (418, 0), (412, -3), (403, 0), (430, -1))
    linked = bytearray(keys)
    for i, (line, delta) in enumerate(cases):
        site = len(keys) + 2*i
        destination = refs[end + site]
        check(line in lines and 0 <= lines[line] < size and 0 <= destination < end and
              word(original, site) == start + lines[line] and
              destination == lines[line] + delta, 'Wrong message token destination')
        linked.extend(struct.pack('<H', start + destination))
    body = [(site, kind, refs[site] if kind == 'code_offset' else target)
            for site, kind, target in local if site < end]
    return code[:end], body, compare(FILL_MESSAGE + ' switch tables', original, linked)


def verify_switches(exe, db, fn, code, base, local):
    """Verify OMF offsets and the complete CD tables outside the code scope."""
    name = scope_name(fn)
    end, dispatchers, cases = SWITCHES[name]
    size, start = fn['size'], fn['offset']
    pos, width = fn['file_offset'] + size, 2*len(cases)
    offset, length = db.segments[fn['segment']]
    check(len(code) == end + width and pos == offset + start + size and
          start + size + width <= length, f'Invalid switch table extent in {name}')
    targets = {site: addr - base for site, kind, addr in local if kind == 'code_offset'}
    expected = {site for site, _ in dispatchers} | set(range(end, len(code), 2))
    check(targets.keys() == expected and
          len(targets) == sum(kind == 'code_offset' for _, kind, _ in local) and
          all(site < end or kind == 'code_offset' for site, kind, _ in local),
          f'Missing or misplaced switch fixup in {name}')
    for site, index in dispatchers:
        check(code[site-3:site] == b'\x2e\xff\xa7' and targets[site] == end + index*2,
              f'Invalid switch dispatcher in {name}')
    lines = {row['line']: row['offset'] - start for row in fn['lines']}
    original = exe[pos:pos+width]
    linked = bytearray()
    for i, (line, step, delta) in enumerate(cases):
        destination = targets[end + 2*i]
        check(line in lines and 0 <= destination < end and
              0 <= lines[line] + step < size and
              word(original, 2*i) == start + lines[line] + step and
              destination == lines[line] + step + delta, f'Wrong switch target in {name}')
        linked.extend(struct.pack('<H', start + destination))
    body_refs = [(site, kind, targets[site] if kind == 'code_offset' else target)
                 for site, kind, target in local if site < end]
    return code[:end], body_refs, compare(name + ' switch tables', original, linked)


_last_debug_index = None


@lru_cache(maxsize=3)
def linked_debug_index(exe):
    """Reuse debug metadata across code, data and loader mutations."""
    global _last_debug_index
    previous = _last_debug_index
    if previous is not None:
        image, db, functions, publics = previous
        # BorlandDebug reads the DOS/NE headers, segment table and NB02 trailer.
        # Keep the image digest current. All code and loader checks use exe.
        if (len(image) == len(exe) and image[:db.header_end] == exe[:db.header_end]
                and image[db.start:] == exe[db.start:]):
            db = copy(db)
            db.sha256 = sha256(exe).hexdigest()
            return db, functions, publics
    db = BorlandDebug(exe)
    index = db, db.indexed_functions, debug_publics(db)
    _last_debug_index = (exe, *index)
    return index


def compare_linked_unit(exe, obj, expected, storage_report=None):
    """Match every public in the object and partition its fixups by function."""
    db, functions, publics = linked_debug_index(bytes(exe))
    storage = {}
    bodies, fixups = omf_code(obj, external=True, storage_bytes=storage)
    check(bodies.keys() == expected.keys(), 'Unexpected linked unit symbols')
    bc502 = uses_bc502(obj)
    by_name = {}
    for fn in functions:
        name = scope_name(fn)
        if name in expected:
            check(name not in by_name, f'Ambiguous public {name}')
            by_name[name] = fn
    check(by_name.keys() == expected.keys(), 'Missing debug scope for linked function')
    layout = OWNED_SEGMENTS.get(next(iter(bodies)), {})
    owned = {}
    if layout:
        owned = verify_owned_segments(exe, db, publics, layout, storage, storage_report)

    results = []
    # Local inline definitions such as random(int) follow the callers.
    destinations = {}
    base = 0
    for name, code in bodies.items():
        destinations[name] = base
        base += len(code)
    for name, code in bodies.items():
        base = destinations[name]
        end = base + len(code)
        local = []
        for site, kind, target in fixups:
            if base <= site < end:
                width = 4 if kind in ('far', 'local_far') else 2
                check(site + width <= end, f'Fixup crosses end of {name}')
                local.append((site-base, kind, target))
        check(len(local) == expected[name], f'Incomplete fixups in {name}')
        tables = None
        if name in TRAVEL_TABLE_BYTES:
            code, local, tables = verify_travel_switches(exe, db, by_name[name], code, base, local)
        elif name == FILL_MESSAGE:
            code, local, tables = verify_message_switch(exe, db, by_name[name], code, base, local)
        elif name in SETUP_SWITCHES:
            code, local, tables = verify_setup_switches(exe, db, by_name[name], code, base, local)
        elif name in STORE_TABLE_BYTES:
            code, local, tables = verify_store_switches(exe, db, by_name[name], code, base, local)
        elif name == TITLE_PROC or name in TRADE_TABLE_BYTES:
            code, local, tables = verify_title_trade_switch(exe, db, by_name[name], code, base, local)
        elif name in (WHO_AM_I, WHO_AM_I_EXPLAIN, DEATH_PROC, EPITAPH_PROC, LOCAL_WND_PROC, RAFT_PROC):
            code, local, tables = verify_party_switch(exe, db, by_name[name], code, base, local)
        elif name in DIALOG_TABLES:
            code, local, tables = verify_gendlg_switch(exe, db, by_name[name], code, base, local)
        elif name == HUNT_RESULTS_PROC:
            code, local, tables = verify_results_switch(exe, db, by_name[name], code, base, local)
        elif name == SCORE_PROC:
            code, local, tables = verify_score_switch(exe, db, by_name[name], code, base, local)
        elif name in SWITCHES:
            code, local, tables = verify_switches(exe, db, by_name[name], code, base, local)
        if name in DIRECT_CALLS:
            targets = DIRECT_CALLS[name]
            sites = [i+2 for i in range(len(code)-3) if code[i:i+2] == b'\x0e\xe8']
            check(len(sites) == len(targets), f'Incorrect direct call count in {name}')
            for site, target in zip(sites, targets):
                destination = (base + site + 2 + word(code, site)) & 0xffff
                check(destinations.get(target) == destination, f'Incorrect direct call in {name}')
                local.append((site, 'direct_call', target))
        result = resolve_function(exe, db, publics, by_name[name], code, local, owned, bc502)
        if name in EVENT_NAMES:
            result['object_symbol'] = EVENT_NAMES[name]
        if name == RIVER_SETUP:
            result['object_symbol'] = RIVER_SETUP_OMF
        if tables is not None:
            result['switch_tables'] = tables
        if name == MESSAGE_INIT:
            result['startup'] = verify_message_startup(exe, publics, by_name[name], storage[4])
        if name in UNCREDITED or name == TRAVEL_INIT:
            result['omf_code_offset'] = base
            if name == LAST_LANDMARK:
                result.update(omf_code_segment=0xc001, omf_code_offset=0)
            result['original_file_offset'] = by_name[name]['file_offset']
        results.append(result)
    return results


def compare_linked_function(exe, obj, name, expected_fixups):
    result, = compare_linked_unit(exe, obj, {name: expected_fixups})
    return result


def verify_event_vtable(exe, ne, dgroup, publics, cls, value):
    """Check the two NE far pointers behind the linked event table symbol."""
    table = ne + word(exe, ne + 0x22)
    sector, length, flags, _ = struct.unpack_from('<4H', exe, table + 8*(dgroup-1))
    base = sector << word(exe, ne + 0x32)
    check(flags & 0x101 == 0x101 and value + 8 <= length, 'Missing event vtable')
    targets = {}
    for i in range(word(exe, base+length)):
        kind, action, site, seg, off = struct.unpack_from(
            '<BBHHH', exe, base+length+2+8*i)
        if value <= site < value+8:
            check((kind, action) == (3, 0) and site not in targets,
                  'Unexpected event vtable relocation')
            targets[site] = (seg, off)

    setter = cls if cls in ('CDeath', 'CWellAgain') else 'CRandomEvent'
    methods = [f'@{setter}@SetPending$qi', f'@{cls}@DoEvent$qv']
    check(len(targets) == 2, f'Incomplete event vtable for {cls}')
    for i, method in enumerate(methods):
        site = value + 4*i
        check(len(publics.get(method, [])) == 1, f'Cannot resolve {method}')
        dest = publics[method][0]
        check(targets.get(site) == (dest['segment'], dest['value']) and
              struct.unpack_from('<HH', exe, base+site) == (0xffff, 0),
              f'Incorrect event vtable entry for {method}')


def literal_address(exe, ne, dgroup, block, module, publics, addend, prefix, name):
    """Resolve a reference by checking complete compiled pools in NE data."""
    entry = ne + word(exe, ne + 0x22) + 8*(dgroup-1)
    check(0 < dgroup <= word(exe, ne + 0x1c) and word(exe, entry+4) & 1,
          'Invalid NE data segment')
    start = word(exe, entry) << word(exe, ne + 0x32)
    length = word(exe, entry+2) or 65536
    check(start and start + length <= len(exe), 'Truncated DGROUP')
    data = exe[start:start + length]
    if module == 'GENDLG':
        # The profile reader and writer each contribute a copy of "location".
        _, address, _ = OWNED_SEGMENTS['@FilterChars$quiui'][2]
        start = address + POOL_PREFIX[module]
        check(len(block) == 71 and addend in (0, 9, 24, 33, 61) and
              data.find(block) == data.rfind(block) == start, 'Invalid message dialog literals')
        return start + addend
    if module == 'TITLE':
        # The two theme pairs, list labels and initialization strings
        # immediately follow showTitle in the same DGROUP contribution.
        _, address, _ = OWNED_SEGMENTS[TITLE_PROC][2]
        begin = address + POOL_PREFIX[module]
        check(len(block) == 110 and block.count(b'\0') == 12 and
              data[begin:begin+len(block)] == block, 'Wrong title literal block')
        return begin + addend
    if module == 'STORE':
        # The complete pool starts after the initialized slist pointer.
        # This includes all copies of "first" and the repeated price format.
        _, address, _ = OWNED_SEGMENTS[STORE_PROC][2]
        begin = address + POOL_PREFIX[module]
        check(len(block) == 251 and data[begin:begin + len(block)] == block,
              'Wrong store literal block')
        return begin + addend
    if module in ('WELCOME', 'STRTDATE'):
        # The callback owns the filename immediately before the two error
        # strings. The store also uses WelcomeDlgProc as an error caption.
        lead = b'welcome.wav\0' if module == 'WELCOME' else b'leaving.wav\0'
        pos = data.find(block)
        check(block.startswith(lead) and pos > 0 and data[pos-1] == 0 and
              data.find(block, pos+1) == -1, 'Missing or ambiguous dialog literals')
        return pos + addend
    if module == 'RAFTING':
        # Include all three separate copies of the audio filename.
        check(len(block) == 404 and data[0x16ea:0x187e] == block, 'Wrong rafting data')
        return 0x16ea + addend
    if module == 'HUNTING':
        check(len(block) == 380 and block == data[0x156e:0x16ea], 'Wrong animal frequency array')
        if name == '@InitHuntDlg$qui':
            check(addend in (340, 368), 'Invalid hunting dialog literals')
        else:
            check(name in HUNT_ARRAYS, 'Unexpected hunting array')
            begin, fields = HUNT_ARRAYS[name]
            check(0x156e + addend in range(begin, begin + 20*len(fields), 20), 'Wrong animal array offset')
        return 0x156e + addend
    if module == 'LOADSAVE':
        # The three automatic filters and all string literals follow the
        # initialized game title in the same DGROUP contribution.
        _, address, _ = OWNED_SEGMENTS['@LoadGame$qui'][2]
        begin = address + POOL_PREFIX[module]
        check(len(block) == 515 and data[begin:begin + len(block)] == block,
              'Wrong file dialog literal block')
        return begin + addend
    if module == 'TRDMODEL':
        # The two arrays and both copies of "%d %s" follow dealdone.
        _, address, _ = OWNED_SEGMENTS['@SETUPTRADE$QSS'][2]
        begin = address + POOL_PREFIX[module]
        check(data[begin:begin + len(block)] == block, 'Wrong trade literal block')
        return begin + addend
    if module == 'GRAVES':
        # The profile section, key and strings follow the grave pointer.
        _, address, _ = OWNED_SEGMENTS['@CGrave@$bctr$qv'][2]
        begin = address + POOL_PREFIX[module]
        check(len(block) == 207 and block.count(b'\0') == 22 and
              data.find(block) == begin and data.find(block, begin+1) == -1,
              'Wrong grave literal block')
        return begin + addend
    if module == 'RIVER':
        check(block == b'STATIC\0crssingw.wav\0' and addend in (0, 7) and
              data.find(block) == 0x10d2 and data.count(block) == 1, 'Invalid RIVER literals')
        return 0x10d2 + addend
    if module == 'RIVMODEL':
        # The guide's wage format occurs seven times in DGROUP. These
        # neighboring literals place it between the GB and RIVER pools.
        left = b'GuideBookDlgProc\0'
        pattern = left + block + b'STATIC\0crssingw.wav\0'
        base = data.find(pattern)
        check(block == b'%d %s\0' and addend == 0 and base >= 0 and
              data.find(pattern, base+1) == -1, 'Wrong RIVMODEL guide format')
        return base + len(left)
    if module == 'TRVBOX':
        # The two constructor diagnostics surround STATIC and PlayTune's
        # extension. The CD stores the same error text twice.
        extension = b'\0.mid\0'
        ext = data.find(extension)
        check(ext >= 0 and data.find(extension, ext+1) == -1,
              'Missing or ambiguous TRVBOX extension')
        check(block[55:61] == extension, 'Invalid TRVBOX extension')
        check(len(block) == 108 and block.count(b'\0') == 6 and
              addend in (0, 21, 49, 56, 61, 82) and block[0:21] == block[61:82] and
              ext > 55 and data[ext-56] == 0 and data[ext-55:ext-55+len(block)] == block,
              'Invalid TRVBOX literals')
        return ext - 55 + addend
    if module == 'LOG':
        # All twelve strings follow the three handles and BoxHeight.
        first = 0x08e2 + POOL_PREFIX['LOG']
        check(len(block) == 417 and block.count(b'\0') == 12 and
              data[first:first+len(block)] == block, 'Invalid journal literals')
        return first + addend
    if module == 'TRAVEL':
        # All 44 strings in the object now form one contiguous CD pool.
        tail_sha = '585dab540861e16235c12a4427aa199612e081047004b36b589a20e12ca12364'
        start = data.find(block)
        check(len(block) == 947 and block.count(b'\0') == 44 and
              digest(block[-73:]) == tail_sha and
              start == 0x11ba and data.find(block, start+1) < 0,
              'Missing or ambiguous DGROUP literal block')
        return start + addend
    if module == 'RNDEVENT':
        left, right = publics.get('_lastevent', []), publics.get('@CWagonFire@', [])
        check(len(left) == len(right) == 1 and
              left[0]['segment'] == right[0]['segment'] == dgroup and
              left[0]['type'] == 'int16', 'Missing event literal anchors')
        lo, hi = left[0]['value'] + 2, right[0]['value']
        verify_event_vtable(exe, ne, dgroup, publics, 'CWagonFire', hi)
        # Both copies of the theft format and all three empty strings
        # occupy separate addresses between the ID and the first vtable.
        ends = [i+1 for i, byte in enumerate(block) if byte == 0]
        check(len(ends) == 13 and lo + len(block) == hi and
              ends[8] == ends[7]+1 and ends[9] == ends[8]+1 and ends[12] == ends[11]+1 and
              data[hi-1:hi] == block[-1:], 'Invalid event literal pool')
        cut = ends[2]
        check(data[lo:lo+cut] == block[:cut], 'Incorrect initial event literals')
        check(data[lo+cut:hi] == block[cut:], 'Incorrect remaining event literals')
        return lo + addend
    if module == 'OREGON' and name == LOCAL_WND_PROC:
        # CreateMainWindow has another copy before the title string.
        # LocalWndProc uses the one immediately preceding the DLL name.
        check(len(block) == 189 and block.startswith(b'Oregon Trail Window\0oregonsp.dll\0')
              and data.find(block) == data.rfind(block) == 0x1d93 and addend == 0,
              'Missing window placement literal')
        return 0x1d93
    if module == 'OREGON' and name == '@MainWindow@CallHelp$qv':
        # Check the entire block between the INI filename and the second
        # window placement string. Another help filename occurs in the menus.
        first = 0x1d05 + len(INI_TEXT)
        check(len(block) == 131 and addend == 0 and block.startswith(b'oregon.hlp\0')
              and data[0x1d05:first] == INI_TEXT and data.find(block) == data.rfind(block) == first,
              'Missing or ambiguous OREGON literal')
        return first
    if prefix:
        # In OREGON the section initializer follows the registered flag.
        # The rest of the literals follow other methods in that module.
        entries = publics.get('@MainWindow@registered', [])
        check(len(entries) == 1 and entries[0]['segment'] == dgroup and
              entries[0]['type'] == 'int16', 'Missing registered flag')
        base = entries[0]['value'] + 2
        check(block.find(b'\0')+1 == prefix and data[base:base+prefix] == block[:prefix],
              'Incorrect array initializer')
        if addend < prefix:
            check(addend == 0, 'Interior initializer offset')
            return base
        block, addend = block[prefix:], addend-prefix
    # Short pools of punctuation or printf formats recur in other units.
    # Restrict those searches to gaps between adjacent debug data publics.
    anchors = {'USERGAME': ('_usergame', '_landmark'),
               'USERMSG': ('_landmark', '_firstevent')}
    lo, hi = 0, length
    if module in anchors:
        left, right = anchors[module]
        check(len(publics.get(left, [])) == len(publics.get(right, [])) == 1,
              'Missing or ambiguous DGROUP anchor pair')
        before, after = publics[left][0], publics[right][0]
        lo, hi = before['value'] + 4, after['value']
        check(before['segment'] == after['segment'] == dgroup and
              before['type'].endswith(' far *') and 0 <= lo < hi <= length,
              'Invalid DGROUP anchor pair')
        check(not any(lo <= s['value'] < hi for group in publics.values()
                      for s in group if s['segment'] == dgroup),
              'Non-adjacent DGROUP anchors')
    if module == 'USERGAME' and block.startswith(bytes(10)):
        # The initialized array precedes the date formatting strings.
        check(data[lo:lo+10] == block[:10], 'Wrong alive initializer')
        if addend < 10:
            check(addend == 0, 'Interior alive initializer offset')
            return lo
        block, addend, lo = block[10:], addend-10, lo+10
    base = data.find(block, lo, hi)
    check(base >= 0 and data.find(block, base+1, hi) == -1,
          'Missing or ambiguous DGROUP literal block')
    return base + addend


def window_class_fields(db, fn):
    """Locate the three far pointers in Register's stack WNDCLASS."""
    locals_ = [s for scope in fn['scopes'] for s in scope['symbols']
               if s['name'] == 'wndclass' and s['type'] == 'tagWNDCLASS']
    check(len(locals_) == 1, 'Missing wndclass local')
    local = locals_[0]
    _, _, size, _, first = db.types[local['type_id']]
    fields = {}
    offset = 0
    for flags, name, t in db.members[first:first+10]:
        width = db.types[t][2]
        check(flags == 0 and width in (2, 4), 'Unexpected WNDCLASS member')
        if width == 4:
            fields[db.names[name]] = (local['value'] + offset) & 0xff
        offset += width
    check(offset == size == 26 and 0xff80 <= local['value'] <= 0x10000-size and
          fields.keys() == {'lpfnWndProc', 'lpszMenuName', 'lpszClassName'},
          'Invalid WNDCLASS layout')
    return fields


def verify_setting_buttons(exe, fn, code, site, original, *, require_exact=False):
    """Verify each setting and the two lower choices sharing the last call."""
    if scope_name(fn) == SIM_SPEED_PROC:
        calls = {216: (216, 350), 240: (240, 352)}
    else:
        calls = {216 if require_exact else 215: (216, 354), 234: (234, 355), 258: (258, 357)}
    check(site in calls and calls[site][0] == original, 'Wrong setting button site')
    control = calls[site][1]
    push = struct.pack('<BBH', 0x56, 0x68, control)
    start = fn['file_offset'] + original
    check(exe[start-7:start] == push + bytes.fromhex('6a019a'), 'Wrong CD setting button')
    check(code[site-7:site-3] == push, 'Wrong setting button ID')
    check(code[site-3:site] == bytes.fromhex('6a019a'), 'Wrong setting button call')
    if site == max(calls):
        shared = struct.pack('<BBH', 0x56, 0x68, control-1)
        check(code[site-13:site-9] == shared, 'Wrong setting button ID')
        check(code[site-9:site-7] == bytes.fromhex('eb04'), 'Wrong setting button branch')
        check(exe[start-13:start-7] == shared + bytes.fromhex('eb04'), 'Wrong CD setting button')


def resolve_function(exe, db, publics, fn, code, fixups, owned, bc502=False, *, require_exact=False):
    """Project one function into its original Win16 link context.

    Resolve data addresses, internal calls and API ordinals independently from
    the debug publics. Check every loader relocation against the NE records.
    No original function bytes participate in resolving the candidate.
    """
    name = scope_name(fn)
    start, size, seg = fn['offset'], fn['size'], fn['segment']
    projected = bytearray(code)
    shifted_sites = {}
    # Independent exact-only compiler tests may never shift a fixup to
    # accommodate a known BC5 instruction difference.
    if require_exact:
        check(len(code) == size, f'Unexpected size for {name}')
    elif name in RESIZED_WIP:
        sites, original_hash, linked_hash = RESIZED_WIP[name]
        spans = INSTRUCTION_SPANS.get(name)
        if bc502 and name in BC502_EXACT:
            sites, linked_hash, spans = {}, original_hash, None
        elif bc502 and name in BC502_WIP:
            sites, linked_hash, spans = BC502_WIP[name]
        shifted_sites = dict(sites)

    ne = struct.unpack_from('<I', exe, 60)[0]
    dgroup = word(exe, ne + 0x0e)
    module_table = ne + word(exe, ne + 0x28)
    module_names = ne + word(exe, ne + 0x2a)
    modules = [None]
    for i in range(word(exe, ne + 0x1e)):
        pos = module_names + word(exe, module_table + 2*i)
        modules.append(exe[pos+1:pos+1+exe[pos]].decode('ascii'))

    offset, length = db.segments[seg]
    relocations = offset + length
    loader = {}
    for i in range(word(exe, relocations)):
        kind, target, site, index, ordinal = struct.unpack_from(
            '<BBHHH', exe, relocations+2+8*i)
        if start <= site < start + size:
            check(site-start not in loader, f'Duplicate NE fixup in {name}')
            if (kind, target) == (5, 5):
                # Windows adds a KERNEL selector increment or shift to the immediate.
                check(name in ('@AnimationObject@GetPixel$qii', CLEAR_OFFSCREEN) and
                      0 < index < len(modules),
                      'Unexpected additive import')
                loader[site-start] = (kind, target, modules[index], ordinal)
                continue
            if (kind, target) in ((2, 0), (2, 4), (5, 0)):
                loader[site-start] = (kind, target, index, ordinal)
                continue
            check(kind == 3 and target in (0, 1), f'Unexpected NE fixup in {name}')
            if target == 1:
                check(0 < index < len(modules), 'Invalid NE import module')
                loader[site-start] = (modules[index], ordinal)
            else:
                loader[site-start] = (index, ordinal)  # segment and offset

    resolved = []
    occupied = set()
    # Extracted units refer to these file-local variables as externals.
    locals_by_unit = {('OREGON', '_firstShop'): 'firstShop',
                      ('USERMSG', '_supplylist'): 'supplylist',
                      ('RNDEVENT', '_mainwind'): 'mainwind',
                      ('RIVMODEL', '_crossingmethod'): 'crossingmethod',
                      ('RIVMODEL', '_safetyfactor'): 'safetyfactor',
                      ('RIVMODEL', '_delaydays'): 'delaydays',
                      ('TRAVEL', '_shutDown'): 'shutDown',
                      ('TRAVEL', '_atLandmark'): 'atLandmark',
                      ('LOADSAVE', '_currentgamename'): 'currentgamename',
                      ('LOG', '_BoxHeight'): 'BoxHeight',
                      ('GB', '_current_item'): 'current_item',
                      ('GENDLG', '_defaultStr'): 'defaultStr',
                      ('GENDLG', '_theJustify'): 'theJustify',
                      ('INTRO', '_current_item'): 'current_item',
                      ('GENDLG', '_theStyle'): 'theStyle',
                      ('GENDLG', '_theTitle'): 'theTitle',
                      ('GENDLG', '_theText'): 'theText',
                      ('GENDLG', '_theResult'): 'theResult',
                      ('TRADE', '_lastTradeItem'): 'lastTradeItem',
                      ('STORE', '_slist'): 'slist',
                      ('TITLE', '_showTitle'): 'showTitle',
                      ('TRAVEL', '_traveling'): 'traveling',
                      ('MCIWRAP', '_no_sound'): 'no_sound',
                      ('USERGAME', '_monthdays'): 'monthdays',
                      ('USERGAME', '_lpWeather'): 'lpWeather',
                      ('USERGAME', '_Company'): 'Company',
                      ('USERGAME', '_GameName'): 'GameName',
                      ('USERGAME', '_GameFormatVersion'): 'GameFormatVersion',
                      ('USERGAME', '_hWeather'): 'hWeather'}
    if fn['module'] == 'ABOUT':
        for field, *_ in OWNED_SEGMENTS[ABOUT_PROC][3][2]:
            locals_by_unit['ABOUT', '_' + field] = field
    if fn['module'] == 'TRDMODEL':
        for _, _, entries in OWNED_SEGMENTS['@SETUPTRADE$QSS'].values():
            for field, *_ in entries:
                locals_by_unit['TRDMODEL', '_' + field] = field
    game_strings = {'_Company': 'signed char[5]', '_GameName': 'signed char[29]',
                    '_GameFormatVersion': 'signed char[4]'}
    pointers = {'_traveling': 'TravelClass far *',
                '_usergame': 'CUserGame far *', '_landmark': 'CLandmark far *',
                '_grave': 'CGrave far *', '@Main@iniFileName': 'signed char far *'}
    prefix = 0
    wndclass = window_class_fields(db, fn) if name == '@MainWindow@Register$qv' else None
    if name == '@MainWindow@SetupGameConfig$qv':
        # BCC writes an automatic array initializer ahead of pooled strings
        # in _DATA. Match its size to both the local and the SCOPY call.
        sections = [s for scope in fn['scopes'] for s in scope['symbols']
                    if s['name'] == 'section']
        sites = [i for i, kind, _ in fixups if kind == 'literal' and word(code, i) == 0]
        check(len(sections) == len(sites) == 1, 'Missing unique section initializer')
        section, site = sections[0], sites[0]
        prefix = db.types[section['type_id']][2]
        check(section['type'] == f'signed char[{prefix}]' and
              code[site+2:site+5] == struct.pack('<BH', 0xb9, prefix) and
              (site+6, 'far', 'F_SCOPY@') in fixups, 'Wrong array initializer size')
    if name in HUNT_ARRAYS:
        begin, fields = HUNT_ARRAYS[name]
        sites = sorted(i for i, kind, _ in fixups if kind == 'literal')
        check(len(sites) == len(fields), 'Missing animal translation array')
        for index, (field, site) in enumerate(zip(fields, sites)):
            arrays = [s for scope in fn['scopes'] for s in scope['symbols']
                      if s['name'] == field and s['type'] == 'int16[10]']
            check(len(arrays) == 1 and word(code, site) == begin - 0x156e + 20*index, 'Missing animal translation array')
            array = arrays[0]
            dest = (array['value'] + 32768) % 65536 - 32768
            if name == '@Hunt@$bctr$qv':
                # BC5 keeps j on the stack instead of in DX, above the translation array.
                check(dest == -38, 'Incorrect animal translation local')
                if not require_exact:
                    dest -= 2
            lea = (struct.pack('<BBb', 0x8d, 0x46, dest) if -128 <= dest < 0 else
                   struct.pack('<BBh', 0x8d, 0x86, dest))
            check(db.types[array['type_id']][2] == 20 and site >= len(lea)+4 and
                  code[site-len(lea)-4:site-2] == lea + bytes([0x16, 0x50]) and
                  code[site+2:site+5] == struct.pack('<BH', 0xb9, 20) and
                  (site+6, 'far', 'F_SCOPY@') in fixups, 'Incorrect animal translation copy')
    if name == '@CUserGame@GetVictim$qv':
        arrays = [s for scope in fn['scopes'] for s in scope['symbols']
                  if s['name'] == 'alive' and s['type'] == 'int16[5]']
        sites = [i for i, kind, _ in fixups if kind == 'literal' and
                 word(code, i) == POOL_PREFIX['USERGAME']]
        check(len(arrays) == len(sites) == 1, 'Missing alive initializer')
        array, site = arrays[0], sites[0]
        check(db.types[array['type_id']][2] == 10 and site >= 7 and
              code[site-7:site-2] == bytes([0x8d, 0x46, array['value'] & 255, 0x16, 0x50]) and
              code[site+2:site+5] == struct.pack('<BH', 0xb9, 10) and
              (site+6, 'far', 'F_SCOPY@') in fixups, 'Incorrect alive array copy')
    if name in ('@SETUPTRADE$QSS', '@GETTRADERBMP$QV'):
        # Each automatic initializer is copied from DGROUP to the stack.
        if name == '@SETUPTRADE$QSS':
            local, typename, array_size, index = 'available', 'int16[8]', 16, 0
        else:
            local, typename, array_size, index = 'people', 'uint16[9]', 18, 16
        arrays = [s for scope in fn['scopes'] for s in scope['symbols'] if s['name'] == local]
        sites = [i for i, kind, _ in fixups if kind == 'literal' and
                 word(code, i) == POOL_PREFIX['TRDMODEL'] + index]
        check(len(arrays) == len(sites) == 1, f'Missing trade initializer for {local}')
        array, site = arrays[0], sites[0]
        slot = array['value'] - 0x10000
        check(array['type'] == typename and db.types[array['type_id']][2] == array_size and
              -128 <= slot <= -array_size and site >= 7 and
              code[site-7:site-2] == struct.pack('<BBbBB', 0x8d, 0x46, slot, 0x16, 0x50) and
              code[site+2:site+5] == struct.pack('<BH', 0xb9, array_size) and
              (site+6, 'far', 'F_SCOPY@') in fixups, f'Incorrect trade copy for {local}')
    if name == FILL_MESSAGE:
        # Check the far argument array and the date copied before the two passes.
        fields = {v['name']: (v['type'], v['value'] - 0x10000, db.types[v['type_id']][2])
                  for scope in fn['scopes'] for v in scope['symbols']}
        check(fields.get('deathtime') == ('CSimTime', -320, 26) and
              fields.get('arglist') == ('void far *[6]', -294, 24) and
              fields.get('formatstr') == ('signed char[256]', -270, 256) and
              code[21:27] == bytes.fromhex('8d86c0fe1650') and
              code[38:41] == bytes.fromhex('b91a00') and
              (42, 'far', 'F_SCOPY@') in fixups, 'Invalid message date copy')
        call = (661, 'far', '_strchr') if require_exact else (665, 'far', '@strchr$qnci')
        check(call in fixups, 'Missing strchr call' if require_exact else 'Missing strchr overload')
    if name == STORE_INFO:
        call = (2415, 'far', '_strstr') if require_exact else (2406, 'far', '@strstr$qncnxc')
        check(call in fixups, 'Missing strstr call' if require_exact else 'Missing strstr overload')
    if fn['module'] == 'RAFTING':
        # Match each automatic array to its debug name, element type and
        # copy size. The three calls to OpenMCI use distinct string offsets.
        arrays = {
            '@Rafting@$bctr$qv': (0, 'int16[5]', ('w', 'h', 'f', 't')),
            '@Rafting@MoveLittleRaft$qui': (40, 'int16[60]', ('little_raft_path',)),
            '@Rafting@MoveRocks$qui': (160, 'int32[12]', ('startx', 'endx')),
        }
        if name in arrays:
            offset, typename, fields = arrays[name]
            for local in fields:
                matches = [s for scope in fn['scopes'] for s in scope['symbols']
                           if s['name'] == local and s['type'] == typename]
                sites = [i for i, kind, _ in fixups if kind == 'literal' and word(code, i) == offset]
                check(len(matches) == len(sites) == 1, f'Missing raft initializer for {local}')
                size_bytes = db.types[matches[0]['type_id']][2]
                site = sites[0]
                check(code[site+2:site+5] == struct.pack('<BH', 0xb9, size_bytes) and
                      (site+6, 'far', 'F_SCOPY@') in fixups, f'Wrong raft copy for {local}')
                offset += size_bytes
        strings = {
            '@Rafting@RaftMessageLoop$qui': ({74: 256, 500: 268, 570: 284} if require_exact else
                                             {74: 256, 498: 268, 566: 284}),
            RAFT_PROC: ({413: 296, 883: 336, 887: 308} if require_exact else
                        {365: 296, 818: 336, 822: 308}),
            '@InitRaftDlg$qui': {167: 348, 171: 392},
        }
        check({i: word(code, i) for i, kind, _ in fixups
               if kind == 'literal' and word(code, i) >= 256} == strings.get(name, {}),
              'Incorrect rafting string offset')
    # Automatic arrays precede the string literals in these methods.
    initializers = {
        '@LoadGame$qui': (POOL_PREFIX['LOADSAVE'], ('szFilter',)),
        '@SaveGame$qui': (POOL_PREFIX['LOADSAVE'] + 27, ('szFilter',)),
        '@ExportLog$qui': (POOL_PREFIX['LOADSAVE'] + 54, ('szFilter',)),
        '@LegendList@Save$qv': (POOL_PREFIX['LEGENDS'], ('sectionName', 'entryName', 'str')),
        '@CGrave@GraveSetting$qv': (POOL_PREFIX['GRAVES'], ('section', 'var')),
        GUIDE_PROC: (0, ('filename', 'ext')),
    }
    if name in initializers:
        offset, fields = initializers[name]
        for local in fields:
            arrays = [s for scope in fn['scopes'] for s in scope['symbols']
                      if s['name'] == local]
            sites = [i for i, kind, _ in fixups if kind == 'literal' and word(code, i) == offset]
            check(len(arrays) == len(sites) == 1, f'Missing initializer for {local}')
            array, site = arrays[0], sites[0]
            array_size = db.types[array['type_id']][2]
            check(array['type'] == f'signed char[{array_size}]' and
                  code[site+2:site+5] == struct.pack('<BH', 0xb9, array_size) and
                  (site+6, 'far', 'F_SCOPY@') in fixups, f'Wrong initializer size for {local}')
            offset += array_size
    for site, kind, target in fixups:
        if kind == 'literal':
            # The compiled word is an offset into the verified local block.
            if wndclass and word(code, site) == 0:
                field = wndclass['lpszMenuName']
                check(site >= 6 and code[site-6:site] ==
                      bytes([0x8c, 0x5e, field+2, 0xc7, 0x46, field]) and
                      target.startswith(b'MAINMENU\0'), 'Invalid window menu pointer')
                region = range(site-6, site+2)
            elif ((name == '@LegendList@Load$qv' and target.startswith(
                    b'no\0', word(code, site) - POOL_PREFIX['LEGENDS'])) or
                  (name == '@TravelClass@CheckContinue$qui' and word(code, site) == 0 and
                   target.startswith(b"Can't Continue\0"))):
                # The first literal initializes a far pointer on the stack.
                local = 'Title' if name == '@TravelClass@CheckContinue$qui' else 'defaultNum'
                pointers_on_stack = [s for scope in fn['scopes'] for s in scope['symbols']
                                     if s['name'] == local]
                check(len(pointers_on_stack) == 1 and
                      pointers_on_stack[0]['type'] == 'signed char far *', f'Missing {local} local')
                field = pointers_on_stack[0]['value'] - 0x10000
                check(-128 <= field <= -4 and site >= 6 and code[site-6:site] ==
                      struct.pack('<BBbBBb', 0x8c, 0x5e, field+2, 0xc7, 0x46, field),
                      f'Invalid {local} pointer')
                region = range(site-6, site+2)
            elif fn['module'] == 'LOADSAVE' and code[site-2:site] != b'\x1e\x68':
                # Each dialog writes two constant far pointers into the
                # stack OPENFILENAME. Resolve both words using the TD fields.
                ofn, = [s for scope in fn['scopes'] for s in scope['symbols']
                        if s['name'] == 'ofn' and s['type'] == 'tagOFN']
                index = ofn['type_id']
                tag, label, width, _, first = db.types[index]
                check(tag == 0x1e and width == 72, 'Invalid OPENFILENAME')
                fields = db.aggregate(index, first, label)['fields']
                offsets = {}
                position = 0
                for field in fields:
                    if field['name'] in ('lpstrTitle', 'lpstrDefExt'):
                        check(field['type'] == 'signed char far *', 'Invalid file dialog field')
                        offsets[field['name']] = position
                    position += db.types[field['type_id']][2]
                check(position == width and offsets == {'lpstrTitle': 44, 'lpstrDefExt': 56},
                      'Invalid file dialog fields')
                start_in_pool = word(code, site) - POOL_PREFIX['LOADSAVE']
                extension = b'TXT\0' if name == '@ExportLog$qui' else b'GAM\0'
                member = 'lpstrDefExt' if target.startswith(extension, start_in_pool) else 'lpstrTitle'
                field = ofn['value'] - 0x10000 + offsets[member]
                check(site >= 6 and -128 <= field <= -4 and code[site-6:site] ==
                      struct.pack('<BBbBBb', 0x8c, 0x5e, field+2, 0xc7, 0x46, field),
                      'Invalid file dialog pointer')
                region = range(site-6, site+2)
            elif name == FILL_MESSAGE and word(code, site) == 13:
                # '@2' supplies an empty string by writing DS and the offset
                # directly into the automatic argument array.
                check(site == 343 and target == b'%d %s\0On \0, \0\0' and
                      code[site-7:site] == bytes.fromhex('368c5f0236c707'),
                      'Invalid message argument literal')
                region = range(site-7, site+2)
            elif name == '@CRandomEvent@DoEvent$qv':
                # Store the selector and offset in currentevent.summary.
                record = owned['_currentevent'][0]
                check(site >= 8 and code[site-8:site-6] == b'\x8c\x1e' and
                      code[site-4:site-2] == b'\xc7\x06' and
                      (site-6, 'owned', '_currentevent') in fixups and
                      (site-2, 'owned', '_currentevent') in fixups and
                      word(code, site-6) == record+14 and word(code, site-2) == record+12 and
                      word(code, site) == 0, 'Invalid event summary pointer')
                region = range(site, site+2)
            else:
                check(site >= 2 and code[site-2:site] == bytes([0x1e, 0x68]),
                      'Expected PUSH DS and string offset')
                region = range(site-2, site+2)
            check(occupied.isdisjoint(region), 'Overlapping literal fixup')
            occupied.update(region)
            addend = word(code, site)
            # The standalone SimTime object starts its pool at zero.
            # The USERGAME object stores the calendar and prices before it.
            pool = POOL_PREFIX.get(fn['module'], 0) if owned else 0
            if fn['module'] == 'OREGON' and name not in (
                    SIM_SPEED_PROC, HUNT_TIME_PROC, HUNT_RESULTS_PROC,
                    '@PaintHuntResultsDlg$quin15HuntResultsInfo'):
                pool = 0  # Other OREGON objects have no initialized globals.
            check(0 <= addend - pool < len(target), 'Invalid literal offset')
            if fn['module'] == 'TRVDLG' and name in (
                    '@DROPDLGPROC$QUIUSUSL', '@InitDropDlg$quin8DropInfo',
                    '@DropErrorMessage$quiui', '@GetDropChoice$quin8DropInfo'):
                # All four routines share one literal block. Check each
                # repeated suffix by site as well as the complete CD data.
                drop, item, empty = (237, 1594, 765) if require_exact else (229, 1588, 764)
                sites = {
                    '@DROPDLGPROC$QUIUSUSL': {drop: 0},
                    '@InitDropDlg$quin8DropInfo': {
                        83: 12, 364: 24, 416: 27, 565: 38, 617: 41, 775: 52, 827: 55,
                        976: 66, 1028: 69, 1177: 80, 1229: 83, 1340: 94, item: 99, item+4: 147},
                    '@DropErrorMessage$quiui': {15: 161, 108: 187, 127: 189},
                    '@GetDropChoice$quin8DropInfo': {empty: 233, empty+4: 210},
                }
                check(sites[name].get(site) == addend - DROP_STRING_OFFSET,
                      'Incorrect Drop dialog string offset')
            if fn['module'] == 'TRVBOX':
                # Each constructor owns one copy of the error text.
                targets = {
                    '@LandmarkDisplay@$bctr$quiuiui': {115: 0, 119: 21, 400: 49},
                    '@LandmarkDisplay@PlayTune$qui': {160: 56},
                    '@TrottyOxClass@$bctr$quiuiui': {250: 61, 254: 82},
                }
                check(targets.get(name, {}).get(site) == addend, 'Invalid TRVBOX literal site')
            if fn['module'] == 'RNDEVENT':
                # Distinguish the repeated formats and empty strings by
                # their callers, even if a swap preserves the whole pool.
                sites = {
                    '@CRandomEvent@DoEvent$qv': {18: 0},
                    '@CEatAnOx@DoEvent$qv': {132: 26, 354: 32},
                    '@CDeath@DoEvent$qv': {115: 35, 151: 51, 195: 75, 245: 103, 301: 135, 349: 171},
                    '@CAbandonedWagon@DoEvent$qv': {220: 172},
                    '@CSpoiledMeat@DoEvent$qv': {136: 173},
                    '@CThief@DoEvent$qv': {(511 if require_exact else 510): 179},
                    '@CWagonFire@DoEvent$qv': {336: 185},
                }
                check(sites.get(name, {}).get(site) == addend, 'Invalid event literal site')
            value = literal_address(exe, ne, dgroup, target, fn['module'], publics,
                                    addend - pool, prefix, name)
            struct.pack_into('<H', projected, site, value)
            resolved.append(dict(offset=site, kind=kind, name=f'_DATA+{addend:#x}',
                                 dgroup_offset=value))
            continue
        if kind == 'code_offset':
            region = range(site-3, site+2)
            check((name in SWITCHES or name in SETUP_SWITCHES or
                   name in (SCORE_PROC, HUNT_RESULTS_PROC, TITLE_PROC, FILL_MESSAGE, WHO_AM_I, WHO_AM_I_EXPLAIN) or
                   name in (DEATH_PROC, EPITAPH_PROC, LOCAL_WND_PROC, RAFT_PROC) or name in TRADE_TABLE_BYTES or
                   name in DIALOG_TABLES or name in STORE_TABLE_BYTES or
                   name in TRAVEL_TABLE_BYTES) and occupied.isdisjoint(region),
                  'Unexpected CODE offset')
            occupied.update(region)
            struct.pack_into('<H', projected, site, start + target)
            resolved.append(dict(offset=site, kind=kind, name=name, table_offset=target))
            continue
        # BC5 declares the non-const strchr overload with C++ linkage.
        # The CD debug public uses the C spelling with the same far pointer ABI.
        overload = name in (FILL_MESSAGE, '@GetLastDlgLoc$qnzcn7tagRECT') and target == '@strchr$qnci'
        if overload and name == '@GetLastDlgLoc$qnzcn7tagRECT':
            check(kind == 'far' and site in (127, 213, 297) and
                  code[site-9:site] == bytes.fromhex('6a20ff76fcff76fa9a'), 'Invalid strchr call')
            target = '_strchr'
        elif overload:
            check(kind == 'far' and site == 665 and code[site-9:site] ==
                  bytes.fromhex('6a40ff76f8ff76f69a'), 'Invalid strchr call')
            target = '_strchr'
        price = name == STORE_INFO and target == '@strstr$qncnxc'
        if price:
            # BC5's non-const overload takes the price buffer and a far
            # pointer to the decimal point. The CD calls the C runtime.
            check(kind == 'far' and site == 2406 and
                  any(at == 2397 and form == 'literal' and pool[85:87] == b'.\0'
                      for at, form, pool in fixups) and
                  code[2395:2406] == bytes.fromhex('1e685900168d865aff509a'),
                  'Invalid strstr call')
            target = '_strstr'
        local = locals_by_unit.get((fn['module'], target))
        if name in (WHO_AM_I, STORE_PROC) and target == '_dlgProc':
            matches = dialog_callback(db, fn['module'])
        elif local:
            module, = [m for m in db.modules[1:] if db.names[m[0]] == fn['module']]
            first, count = module[2:4]
            matches = [db.symbol(i) for i in range(first, first+count)
                       if db.names[db.symbols[i][0]] == local]
        else:
            matches = publics.get(target, [])
        check(len(matches) == 1, f'Cannot resolve {target}')
        public = matches[0]
        value, segment = public['value'], public['segment']
        if overload or price:
            check(public['type'] == 'function returning signed char far *',
                  f'Wrong {target[1:]} return type')
        if kind == 'owned':
            region = range(site, site+2)
            check(target in owned, f'Unexpected DGROUP target {target}')
            offset, allowed = owned[target]
            field = word(code, site) - offset
            check(segment == dgroup and field in allowed,
                  f'Unexpected DGROUP target {target}')
            if fn['module'] == 'GENDLG':
                # Text and caption are read as two explicit pointer words.
                last = 1378 if require_exact else 1362
                high_word = name == '@OTMSGBOXPROC$QUIUSUSL' and site in (177, 359, last)
                check(field == (2 if high_word else 0), 'Unexpected DGROUP target in message dialog')
            if target == '_supplylist':
                second = 254 if require_exact else 252
                check(name == '@CSupplyList@FillInSupplies$qnzc' and field == 0 and
                      ((site == 21 and code[15:21] == bytes.fromhex('8c5ef8c746f6')) or
                       (site == second and code[second-2:second] == bytes.fromhex('1e68'))),
                      'Unexpected supplylist reference')
            if target == '_shutDown':
                check(name == TRAVEL_INIT, 'Unexpected shutDown reference')
            if target == '_currentevent':
                check(field in CURRENT_EVENT_FIELDS.get(name, ()), 'Unexpected event field')
            if target == '_events':
                check(field in EVENT_TABLE_FIELDS.get(name, ()), 'Unexpected event table index')
                if name == '_DaysEvents':
                    # Each pending-state check reads a far pointer from a
                    # particular slot, in selector then offset order.
                    if require_exact:
                        slots = {547: 26, 551: 24, 567: 22, 571: 20,
                                 587: 46, 591: 44, 949: 42, 953: 40}
                    else:
                        slots = {545: 26, 549: 24, 565: 22, 569: 20,
                                 585: 46, 589: 44, 948: 42, 952: 40}
                    check(slots.get(site) == field, 'Unexpected daily event pointer')
            if target == '_slist':
                # The constructor and destructor transfer both words of slist.
                # The purchase routine uses LES for the indexed supply slots.
                if name == STORE_PROC:
                    halves = ({120: 2, 123: 0, 144: 0, 151: 2, 155: 0} if require_exact else
                              {120: 2, 123: 0, 141: 0, 148: 2, 152: 0})
                else:
                    check(name == STORE_INFO, 'Unexpected store supply reference')
                    halves = ({2859: 2, 2863: 0, 2879: 2, 2883: 0} if require_exact else
                              {2847: 2, 2851: 0, 2867: 2, 2871: 0})
                    if code[site-2:site] == b'\xc4\x1e':
                        halves[site] = 0
                check(halves.get(site) == field, 'Unexpected store supply pointer')
            if target == '_dlgProc' and name == STORE_PROC:
                halves = ({1339: 2, 1342: 0, 1356: 2, 1360: 0} if require_exact else
                          {1306: 2, 1309: 0, 1324: 2, 1328: 0})
                make, create = (1333, 1363) if require_exact else (1300, 1331)
                check(halves.get(site) == field and (make, 'far', 'MAKEPROCINSTANCE') in fixups and
                      (create, 'far', 'CREATEDIALOG') in fixups, 'Unexpected store callback use')
            elif target == '_dlgProc':
                # Test the saved pointer, pass it to FreeProcInstance, store the
                # MakeProcInstance result and pass that pointer to CreateDialog.
                if require_exact:
                    halves = {279: 0, 286: 2, 290: 0, 902: 2, 905: 0, 919: 2, 923: 0}
                    test, free, make, create = 276, 293, 896, 926
                else:
                    halves = {267: 0, 274: 2, 278: 0, 880: 2, 883: 0, 898: 2, 902: 0}
                    test, free, make, create = 264, 281, 874, 905
                check(name == WHO_AM_I and halves.get(site) == field and
                      code[test:test+3] == bytes.fromhex('66833e') and
                      (free, 'far', 'FREEPROCINSTANCE') in fixups and
                      (make, 'far', 'MAKEPROCINSTANCE') in fixups and
                      (create, 'far', 'CREATEDIALOG') in fixups, 'Unexpected occupation callback use')
            if target == '_DefEditWndProc':
                if name == '@LogClass@$bctr$quiuiui':
                    pair = site if field == 2 else site-3
                    # The CD converts the two-word result to a far pointer
                    # through EAX before saving the original edit procedure.
                    distance = 15 if require_exact else 6
                    check((pair-distance, 'far', 'GETWINDOWLONG') in fixups and
                          (pair, 'owned', target) in fixups and
                          (pair+3, 'owned', target) in fixups and
                          (pair+6, 'callback_segment', '@LOGWNDPROC$QUIUIUIL') in fixups,
                          'Unexpected edit procedure store')
                else:
                    pair = site if field == 2 else site-4
                    check(name == '@LOGWNDPROC$QUIUIUIL' and
                          (pair, 'owned', target) in fixups and
                          (pair+4, 'owned', target) in fixups and
                          (pair+16, 'far', 'CALLWINDOWPROC') in fixups,
                          'Unexpected edit procedure reference')
            struct.pack_into('<H', projected, site, value + field)
        elif kind == 'direct_call':
            check(segment == seg and public['type'].startswith('function returning '),
                  f'Invalid direct call target {target}')
            region = range(site-2, site+2)
            distance = (value - (start + site + 2)) & 0xffff
            struct.pack_into('<H', projected, site, distance)
        elif kind == 'import_offset':
            ne_site = shifted_sites.pop(site, site)
            increment = target == '__AHINCR'
            ordinal = 114 if increment else 113
            check((name == CLEAR_OFFSCREEN or
                   (name == '@AnimationObject@GetPixel$qii' and not increment)) and
                  public['type'] == 'uint16 far *' and segment == (0xc000 | ordinal) and
                  0 < value < len(db.names) and db.names[value] == 'KERNEL' and
                  loader.pop(ne_site, None) == (5, 5, 'KERNEL', ordinal),
                  'Incorrect huge pointer import')
            original_site = fn['file_offset'] + ne_site
            if increment:
                # Both compilers initialize the local ahincr at BP-10.
                region = range(site-3, site+2)
                check(code[site-3:site+2] == exe[original_site-3:original_site+2] ==
                      b'\xc7\x46\xf6\x00\x00', 'Invalid huge pointer increment')
            else:
                # GetPixel shifts DX. ClearOffscreen shifts AX on the CD and BX in BC5.
                region = range(site-1, site+4)
                old = 0xe0 if name == CLEAR_OFFSCREEN else 0xe2
                new = 0xe3 if name == CLEAR_OFFSCREEN and not require_exact else old
                prefix = b'\xb9\x00\x00\xd3'
                check(code[site-1:site+4] == prefix + bytes([new]) and
                      exe[original_site-1:original_site+4] == prefix + bytes([old]),
                      'Invalid huge pointer shift')
        elif kind in ('callback_segment', 'callback_offset'):
            # Both halves must have the same debug public and independently
            # agree with the NE relocation records. The in-segment save
            # dialog uses two chains. Cross-segment selectors are additive.
            selector = kind == 'callback_segment'
            if wndclass:
                # Two MOVs write the selector and offset of the window procedure.
                pair = site if selector else site-5
                field = wndclass['lpfnWndProc'] + (2 if selector else 0)
                check(target == '@WNDPROC$QUIUIUIL' and segment == seg and
                      (pair, 'callback_segment', target) in fixups and
                      (pair+5, 'callback_offset', target) in fixups and site >= 3 and
                      code[site-3:site] == bytes([0xc7, 0x46, field]) and word(code, site) == 0,
                      'Invalid window procedure stores')
                region = range(site-3, site+2)
            else:
                pair = site if selector else site-3
                check((pair, 'callback_segment', target) in fixups and
                      (pair+3, 'callback_offset', target) in fixups and
                      site > 0 and code[site-1] == 0x68 and
                      (word(code, site) == 0 or (not selector and (name, target) in (
                          (GUIDE_PROC, GUIDE_INDEX_PROC),
                          (DEATH_PROC, EPITAPH_PROC),
                          (WHO_AM_I, WHO_AM_I_EXPLAIN),
                          ('@OTMessageBox$quinxzct2ui', '@OTMSGBOXPROC$QUIUSUSL'),
                          (STORE_PROC, STORE_EXPLAIN),
                          ('WINMAIN', '@FIND_PREV_WND$QUIL'),
                          ('@LogClass@$bctr$quiuiui', '@LOGWNDPROC$QUIUIUIL')))),
                      'Invalid callback pushes')
                region = range(site-1, site+2)
            if selector and segment == seg:
                record = (2, 0, segment, 0)
                operand = 0xffff
            elif selector:
                record = (2, 4, segment, value)
                operand = 0
            else:
                record = (5, 0, segment, value)
                operand = 0xffff
            shifted = (*TRAVEL_HANDLERS, TRADE_HANDLE, DEATH_PROC, GUIDE_PROC, LOCAL_WND_PROC)
            if not require_exact and name in shifted:
                ne_site = original_loader_site(name, site)
            else:
                ne_site = shifted_sites.pop(site, site)
            check(segment in db.segments and public['type'].startswith('function returning ') and
                  loader.pop(ne_site, None) == record,
                  f'Incorrect callback target {target}')
            struct.pack_into('<H', projected, site, operand)
        elif kind in ('far', 'local_far'):
            check(site > 0 and code[site-1] == 0x9a, 'Expected a far call')
            if kind == 'local_far':
                check(segment == seg, 'Local far call crosses NE segments')
            else:
                check(code[site:site+4] == bytes(4), 'Unexpected external displacement')
            region = range(site-1, site+4)
            if segment == seg:
                # TLINK relaxes intra-segment far calls to NOP, PUSH CS,
                # CALL rel16. The return address is still a far pointer.
                if target == '@atoi$qnxzc':
                    # The end-of-segment atoi public has no type record.
                    check(name == '@GetLastDlgLoc$qnzcn7tagRECT' and (segment, value) == (8, 0xdf7) and
                          public['type_id'] == 0 and site in (
                              (110, 197, 282, 364) if require_exact else (105, 190, 274, 356)),
                          'Invalid dialog coordinate conversion')
                else:
                    check(public['type'].startswith('function returning '),
                          f'Non-function call to {target}')
                distance = (value - (start + site + 4)) & 0xffff
                struct.pack_into('<BBBH', projected, site-1, 0x90, 0x0e, 0xe8, distance)
                kind = 'same_segment'
            else:
                # Only the lookup in the CD's loader table uses original
                # offsets. Relative calls above keep the actual BC5 sites.
                ne_site = shifted_sites.pop(site, site)
                if name in (SIM_SPEED_PROC, HUNT_TIME_PROC) and target == 'CHECKDLGBUTTON':
                    check(0 < value < len(db.names), 'Missing setting button API')
                    verify_setting_buttons(exe, fn, code, site, ne_site, require_exact=require_exact)
                if not require_exact and name == TRAVEL_COMMAND and site == 1589:
                    # The CD's EN_KILLFOCUS jumps to the EN_SETFOCUS PostMessage
                    # after pushing its own arguments. BC5 emits a second call.
                    # Check the first import normally and prove the jump rejoins it.
                    check(target == 'POSTMESSAGE' and (1567, 'far', target) in fixups and
                          exe[fn['file_offset']+1585:fn['file_offset']+1587] == b'\xeb\xe8' and
                          projected[1563:1567] == projected[1585:1589] == b'\x66\x6a\x00\x9a',
                          'Invalid journal focus notification')
                    struct.pack_into('<HH', projected, site, 0xffff, 0)
                    check(occupied.isdisjoint(region), 'Overlapping journal notification')
                    occupied.update(region)
                    resolved.append(dict(offset=site, kind='shared_call', name=target,
                                         original_offset=1567))
                    continue
                if not require_exact:
                    if name in (SCORE_PROC, SCORE_INIT, HUNT_RESULTS_PROC, STORE_INFO, STORE_EXPLAIN,
                                *TITLE_HANDLERS, *TRADE_HANDLERS, *TRAVEL_HANDLERS):
                        ne_site = original_loader_site(name, site)
                    if name in (ABOUT_PROC, LOCAL_WND_PROC) and site not in RESIZED_WIP[name][0]:
                        ne_site = original_loader_site(name, site)
                    if name in (DEATH_PROC, EPITAPH_PROC, GUIDE_PROC, GUIDE_INDEX_PROC, WILL_VALL_PROC):
                        if target != '@DIBObj@Display$quiii' or site not in RESIZED_WIP[name][0]:
                            ne_site = original_loader_site(name, site)
                if not require_exact and name == '@HUNTDLGPROC$QUIUIUIL' and site == 435:
                    # BC5 routes both cursor handles to the same SetCursor call.
                    cursor = fn['file_offset']
                    check(target == 'SETCURSOR' and ne_site == 495 and
                          code[406:414] == exe[cursor+461:cursor+469] and
                          code[414:416] == bytes.fromhex('eb12') and
                          code[426:434] == exe[cursor+486:cursor+494] and
                          loader.pop(470, None) == ('USER', 69),
                          'Invalid shared hunt cursor call')
                    resolved.append(dict(offset=site, kind='shared_call', name=target,
                                         original_offset=470))
                if not require_exact and name == '@SETUPRIVERCROSSING$QUIS' and site in (468, 479):
                    # Four message IDs now converge on a single FillInMessage
                    # and OTMessageBox pair. The CD has two such pairs.
                    expected, original, shared = {
                        468: ('@CUserMessage@FillInMessage$qui', 331, 157),
                        479: ('@OTMessageBox$quinxzct2ui', 342, 168)
                    }[site]
                    check(target == expected and ne_site == original and
                          all(code[at:at+4] == struct.pack('<BHB', 0x68, msg, 0xe9) and
                              at+6+word(code, at+4) == 463
                              for at, msg in ((147, 1034), (185, 1048), (299, 1050))) and
                          code[460:465] == struct.pack('<BHBB', 0x68, 1065, 0x1e, 0x68) and
                          (465, 'data', '_usermessage') in fixups and
                          loader.pop(shared, None) == (segment, value),
                          'Invalid shared river message call')
                    resolved.append(dict(offset=site, kind='shared_call', name=target,
                                         original_offset=shared))
                if not require_exact and name == STORE_EXPLAIN and site == 1270:
                    # BC5 shares the OK button's Display call with Play. Both
                    # push the same device context but select different bitmaps.
                    start_play = fn['file_offset'] + 1309
                    check(target == '@DIBObj@Display$quiii' and ne_site == 1294 and
                          code[1285:1302] == exe[start_play:start_play+17] and
                          code[1302:1304] == bytes.fromhex('ebdd') and
                          loader.pop(1327, None) == (segment, value),
                          'Invalid shared store bitmap call')
                    resolved.append(dict(offset=site, kind='shared_call', name=target,
                                         original_offset=1327))
                if segment & 0xc000 == 0xc000:
                    if not require_exact and name == '@MainWindow@SetMenus$qui' and site == 0xd9:
                        # The welcome and store cases share the Save Log call
                        # in BC5. The CD has two imports with different flags.
                        a = fn['file_offset']
                        check(target == 'ENABLEMENUITEM' and ne_site == 0xea and
                              code[0xae:0xb5] == b'\x56\x6a\x67\x6a\x01\xeb\x23' and
                              code[0xd3:0xd9] == b'\x56\x6a\x67\x6a\x00\x9a' and
                              exe[a+0xb4:a+0xbe] == b'\x56\x6a\x67\x6a\x01\x9a\xff\xff\x00\x00' and
                              exe[a+0xe4:a+0xea] == code[0xd3:0xd9] and
                              loader.pop(0xba, None) == (db.names[value], segment & 0x3fff),
                              'Invalid shared Save Log call')
                        resolved.append(dict(offset=site, kind='shared_call', name=target,
                                             original_offset=0xba))
                    # Imported publics carry a module-name index and an ordinal.
                    check(0 < value < len(db.names) and
                          loader.pop(ne_site, None) == (db.names[value], segment & 0x3fff),
                          f'Incorrect API at +{site:#x}')
                else:
                    check(segment in db.segments and
                          loader.pop(ne_site, None) == (segment, value),
                          f'Incorrect far call to {target}')
                struct.pack_into('<HH', projected, site, 0xffff, 0)
        else:
            region = range(site, site+2)
            addend = word(code, site)
            check(kind == 'data' and segment == dgroup, f'Unexpected DGROUP target {target}')
            if target == '@MainWindow@szClassName' and wndclass:
                field = wndclass['lpszClassName']
                valid = (public['type'] == 'signed char[14]' and addend == 0 and
                         site >= 6 and code[site-6:site] ==
                         bytes([0x8c, 0x5e, field+2, 0xc7, 0x46, field]))
                region = range(site-6, site+2)
            elif target == '@MainWindow@szClassName' and name == '@MainWindow@CreateMainWindow$qv':
                # CreateWindow takes the class name as its first far pointer.
                valid = (public['type'] == 'signed char[14]' and addend == 0 and
                         site >= 2 and code[site-2:site] == b'\x1e\x68')
                region = range(site-2, site+2)
            elif target == '_basecosts':
                # Borland 3.1 loads the table entry before multiplying.
                # The later compiler uses it directly as an IMUL operand.
                offset, instruction = ((56, b'\x66\x8b\x87') if require_exact else
                                       (50, b'\x66\x0f\xaf\x87'))
                check(name == '@CLandmark@GetCost$qss' and site == offset and value == 0xe8 and
                      public['type'] == 'int32[8]' and code[site-len(instruction):site] == instruction,
                      'Unexpected basecosts reference')
                valid = addend == 0
            elif target == '@Main@huntTime':
                valid = public['type'] == 'uint32' and addend == 0
            elif target in ('_firstevent', '_lastevent'):
                bound = (300, 0x01c0) if target == '_firstevent' else (314, 0x01c2)
                valid = (name == '@CUserGame@NewGame$qv' and (site, value) == bound and
                         addend == 0 and public['type'] == 'int16')
            elif target == '_crossinganimation':
                valid = (name == TRAVEL_CROSSING and site == (703 if require_exact else 700) and
                         addend == 0 and
                         public['type'] == 'int16' and value == 0x2d2e)
            elif target == '_midi_open' and name == TRAVEL_DLG:
                valid = (site == 63 and addend == 4 and value == 0x2dec and
                         public['type'] == 'tagMCI_OPEN_PARMS')
            elif target in MCI_BSS:
                expected_type, _, offsets = MCI_BSS[target]
                valid = public['type'] == expected_type and addend in offsets
            elif target in game_strings:
                valid = public['type'] == game_strings[target] and addend == 0
            elif target in pointers and public['type'] == pointers[target]:
                # A word access can reference either half of a global far pointer.
                valid = addend in (0, 2)
            elif target == '_exe_path':
                valid = (public['type'] == 'signed char[80]' and value == 0x2d44 and addend == 0)
            elif target == '_partname':
                valid = public['type'] == 'signed char[30]' and addend == 0
            elif target == '_usermessage' and public['type'] == 'CUserMessage':
                valid = addend == 0
                if addend and name == '@CSickPerson@DoEvent$qv':
                    # Only the leader's death sets the last word of CUserMessage.
                    record = db.class_info(db.types[public['type_id']][4])
                    last = record['fields'][-1]
                    valid = (last['name'] == 'EndOfJournal' and last['type'] == 'int16' and
                             addend + 2 == record['size'] == 910 and
                             code[site-2:site] == b'\xc7\x06' and word(code, site+2) == 1)
            elif target == '_currentevent' and public['type'] == 'CurrentEvent':
                if name == EVENT_PROC:
                    # answer, guidebookpage
                    sites = ((1135, 20), (1151, 20), (1240, 22)) if require_exact else (
                        (1119, 20), (1127, 20), (1225, 22))
                    valid = (site, addend) in sites
                elif name == INIT_EVENT:
                    # extra lines, title, summary, event ID, bitmap and sound IDs
                    sites = (
                        (339, 24), (359, 24), (691, 10), (731, 14), (735, 12), (1176, 0),
                        (1221, 4), (1269, 8), (1294, 0), (1363, 0), (1409, 6), (1437, 6),
                    ) if require_exact else (
                        (339, 24), (358, 24), (690, 10), (730, 14), (734, 12), (1168, 0),
                        (1213, 4), (1260, 8), (1285, 0), (1354, 0), (1400, 6), (1427, 6))
                    valid = (site, addend) in sites
                elif name == PAINT_EVENT:
                    valid = (site, addend) == (108 if require_exact else 99, 0)
                elif name == TRAVEL_DLG:
                    # eventID, answer, summary, guidebookpage and logsummary.
                    if require_exact:
                        sites = (
                            (2075, 0), (2104, 0), (2185, 20), (2198, 14), (2202, 12),
                            (2228, 20), (2235, 22), (2256, 22), (2300, 20),
                            (2417, 16), (2427, 18), (2431, 16))
                    else:
                        sites = (
                            (2072, 0), (2101, 0), (2181, 20), (2194, 14), (2198, 12),
                            (2224, 20), (2231, 22), (2252, 22), (2296, 20),
                            (2413, 16), (2423, 18), (2427, 16))
                    valid = (site, addend) in sites
                elif name == '@TrottyOxClass@DisplayRandomEvent$quii':
                    valid = site == 17 and addend == 0 and code[15:17] == bytes.fromhex('8b1e')
                elif name == '_raftaccident':
                    valid = (site, addend) == (419 if require_exact else 417, 24)
                elif name == '@LoseSupplies$qsn11CSupplyList':
                    valid = addend == 24  # CurrentEvent::extralines
                elif name == '@DORIVERCROSSING$QUI':
                    # eventnamestring, summary and logsummary (offset, selector).
                    valid = (site, addend) in ((24, 10), (101, 14), (104, 12),
                                                (122, 18), (125, 16))
                else:
                    valid = addend == 0 and name in ('@TravelClass@Display$quiui',
                                                     '@TravelClass@DisplayOxBoxCondition$qui',
                                                     '@TravelClass@HandleRiverCrossingResults$qui',
                                                     '@TravelClass@ContinueOnTrail$quiii')
            elif target in ('@Window@', '@MainWindow@'):
                # Both vtables have one slot. The abstract base dispatches
                # to the Borland pure-virtual handler.
                method = '__fpure_error_' if target == '@Window@' else '@MainWindow@LocalWndProc$quiuil'
                entries = publics.get(method, [])
                table = ne + word(exe, ne + 0x22) + 8*(dgroup-1)
                base = word(exe, table) << word(exe, ne + 0x32)
                end = base + word(exe, table+2)
                records = [struct.unpack_from('<BBHHH', exe, end+2+8*i)
                           for i in range(word(exe, end)) if word(exe, end+4+8*i) == value]
                check(name in ('@MainWindow@$bctr$qv', '@MainWindow@$bdtr$qv') and
                      len(entries) == 1 and entries[0]['segment'] in db.segments and
                      base+value+4 <= end and
                      records == [(3, 0, value, entries[0]['segment'], entries[0]['value'])] and
                      exe[base+value:base+value+4] == struct.pack('<HH', 0xffff, 0),
                      'Invalid window vtable target')
                valid = addend == 0
                kind = 'window_vtable'
            elif (target.startswith('@') and target.endswith('@') and
                  target[1:-1] in ('CRandomEvent', *EVENT_CLASSES)):
                cls = target[1:-1]
                constructors = (('@CRandomEvent@$bctr$qv', '@CRandomEvent@$bctr$qs')
                                if cls == 'CRandomEvent' else (f'@{cls}@$bctr$qui',))
                valid = name in constructors and addend == 0
                verify_event_vtable(exe, ne, dgroup, publics, cls, value)
                kind = 'event_vtable'
            else:
                signed = ('@Main@nCmdShow', '_showTitle', '_current_item', '_atLandmark', '_mci_playing',
                          '_midi_playing', '_midi_available',
                          '@Main@musicOn', '@Main@cdROMversion',
                          '@Main@newLogData', '@Main@newGameData', '@Main@working',
                          '@MainWindow@registered',
                          '_video_256', '@Main@soundOn', '_no_sound',
                          '@Main@simSpeed', '@Main@enableLegends', '@Main@enableEpitaphs')
                scalar = 'int16' if target in signed else 'uint16'
                valid = public['type'] == scalar and addend == 0
            check(valid, f'Unexpected DGROUP target {target}')
            struct.pack_into('<H', projected, site, value + addend)
        check(occupied.isdisjoint(region), f'Overlapping relocation at +{site:#x}')
        occupied.update(region)
        resolved.append(dict(offset=site, kind=kind, name=target))
        if name in (SIM_SPEED_PROC, HUNT_TIME_PROC) and target == 'CHECKDLGBUTTON':
            resolved[-1]['original_offsets'] = [ne_site]
        if overload:
            resolved[-1]['object_symbol'] = '@strchr$qnci'
        if price:
            resolved[-1]['object_symbol'] = '@strstr$qncnxc'
    check(not loader and not shifted_sites, f'Unresolved loader fixups in {name}')
    original = exe[fn['file_offset']:fn['file_offset'] + size]
    result = dict(address=fn['address'], raw=compare(name, original, code),
                  ne_code=compare(name, original, projected), resolved=resolved)
    if require_exact:
        check(original == projected, f'Unexpected instructions or references in {name}')
        return result
    if name == TRAVEL_INIT:
        result['null_arguments'] = verify_travel_init(original, projected, resolved)
    if name in RESIZED_WIP:
        if bc502 and name in BC502_EXACT:
            check(digest(original) == original_hash and result['ne_code']['exact'],
                  f'Unexpected 5.02 body in {name}')
        else:
            check(digest(original) == original_hash and digest(projected) == linked_hash,
                  f'Unexpected resized body in {name}')
            if spans is not None:
                result['instruction_differences'] = instruction_differences(name, original, projected, spans)
                if name == '@TravelClass@OnTheTrail$qv' or (bc502 and name in BC502_RETURNS):
                    jump, = result['instruction_differences']
                    result['return_path'] = verify_return_path(
                        original, projected, jump['original_offset'])
    if name in WORK_IN_PROGRESS:
        extent, runs = WORK_IN_PROGRESS[name]
        different = [i for i, (a, b) in enumerate(zip(original, projected)) if a != b]
        expected = []
        for at, old, new in runs:
            end = at + len(old)//2
            check(original[at:end].hex() == old and projected[at:end].hex() == new,
                  f'Unexpected work-in-progress difference in {name}')
            expected.extend(range(at, end))
        check(len(original) == len(projected) == extent and different == expected,
              f'Unexpected work-in-progress difference in {name}')
        result['differences'] = [dict(offset=i, original=original[i], candidate=projected[i])
                                 for i in different]
        # Keep the differing displacement in the byte report. This explains
        # the control flow without changing either body or counting the scope.
        if len(different) == 1 and different[0] > 0 and original[different[0]-1] == 0xeb:
            result['return_path'] = verify_return_path(original, projected, different[0]-1)
    return result


def compare_message_loop(exe, obj):
    symbols = {name: count for unit, name, count in LINKED_FUNCTIONS if unit == 'oregon'}
    loop, = [r for r in compare_linked_unit(exe, obj, symbols) if r['raw']['name'] == '@Main@MessageLoop$qv']
    return loop


def match_exe(exe, objects, storage_report=None):
    db = BorlandDebug(exe)
    by_name = {}
    for fn in db.functions():
        if fn['symbol']:
            by_name.setdefault(fn['symbol']['name'], []).append(fn)
    results = []
    seen = set()
    for unit, obj in objects.items():
        storage = {}
        bodies, fixups = omf_code(obj, storage_bytes=storage)
        layout = OWNED_SEGMENTS.get(next(iter(bodies)))
        if layout:
            verify_owned_segments(exe, db, debug_publics(db), layout, storage, storage_report)
        check(not fixups, f'Unexpected relocation in {unit}')
        check(len(bodies) == EXE_UNITS[unit], f'Unexpected public count in {unit}')
        for name, code in bodies.items():
            check(name not in seen and len(by_name.get(name, [])) == 1,
                  f'Missing or ambiguous public {name}')
            seen.add(name)
            fn = by_name[name][0]
            start = fn['file_offset']
            result = compare(name, exe[start:start+fn['size']], code)
            result.update(unit=unit, address=fn['address'], file_offset=start)
            results.append(result)
    return results


def verify_usergame_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 4, 'USERGAME', 37)


def verify_landmark_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 5, 'LANDMARK', 7)


def verify_usermsg_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 6, 'USERMSG', 34)


def verify_trvbox_segment(debug, rows, linked):
    # TRVBOX.CPP reads these three resources directly through LockResource.
    # Check the field order and signedness from the original debug types.
    rect = [(n, 'int16') for n in ('x', 'y', 'width', 'height')]
    for index, label, size, fields in (
            (5309, 'LandmarkDisplayRes', 20,
             [(prefix + suffix, 'uint16' if suffix == 'ResID' else 'int16')
              for prefix in ('dib', 'title') for suffix in ('X', 'Y', 'Width', 'Height', 'ResID')]),
            (5316, 'MapRes', 18, rect + [('dibResID', 'uint16')] +
             [(f'path{i}ResID', 'uint16') for i in range(1, 5)]),
            (5322, 'TrottyOxRes', 56, rect +
             [(n, 'int16') for n in ('skyTop', 'skyHeight', 'groundTop', 'groundHeight',
                                      'mountainsTop', 'mountainsDIBWidth', 'mountainsHeight',
                                      'initialMountainOffset')] + [('mountainsRes', 'uint16')] +
             [(n, 'int16') for n in ('grassTop', 'grassDIBWidth', 'grassHeight',
                                      'initialGrassOffset')] + [('grassRes', 'uint16')] +
             [(n, 'int16') for n in ('oxX', 'oxY', 'oxWidth', 'oxHeight')] +
             [('frameRes', 'uint16[5]'), ('landmarkResID', 'uint16')])):
        tag, name, extent, _, first = debug.types[index]
        check(tag == 0x1e and debug.names[name] == label and extent == size, f'Invalid {label}')
        resource = debug.aggregate(index, first, name)
        check(resource['size'] == size and
              [(f['name'], f['type']) for f in resource['fields']] == fields,
              f'Invalid {label} fields')
    return verify_segment(debug, rows, linked, 18, 'TRVBOX', 30)


def verify_rndevent_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 7, 'RNDEVENT', 106)


def verify_mciwrap_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 9, 'MCIWRAP', 8)


def verify_gendlg_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 8, 'GENDLG', 10)


def verify_legends_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 11, 'LEGENDS', 9)


def verify_store_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 16, 'STORE', 10)


def verify_title_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 12, 'TITLE', 5)


def verify_trade_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 20, 'TRADE', 4)


def verify_trdmodel_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 19, 'TRDMODEL', 4)


def verify_loadsave_segment(debug, rows, linked):
    # The DOS free-space calculation uses all but the first of four words.
    tag, name, size, _, first = debug.types[12199]
    check(tag == 0x1e and debug.names[name] == 'diskfree_t' and size == 8,
          'Invalid diskfree_t')
    fields = debug.aggregate(12199, first, name)['fields']
    check([(f['name'], f['type']) for f in fields] ==
          [(n, 'uint16') for n in ('total_clusters', 'avail_clusters',
                                   'sectors_per_cluster', 'bytes_per_sector')],
          'Incorrect diskfree_t fields')
    return verify_segment(debug, rows, linked, 33, 'LOADSAVE', 5)


def verify_graves_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 25, 'GRAVES', 6)


def verify_log_segment(debug, rows, linked):
    # LOG.CPP uses a separate packed resource to place the edit control.
    cls = debug.class_info(166)
    check((cls['name'], cls['size']) == ('LogClass', 20) and
          [f['name'] for f in cls['fields']] ==
          ['hLogBox', 'hLogBuffer', 'NewWndProcInst', 'panel', 'rect'], 'Invalid LogClass')
    tag, name, size, _, first = debug.types[4926]
    check(tag == 0x1e and debug.names[name] == 'LogRes' and size == 10, 'Invalid LogRes')
    resource = debug.aggregate(4926, first, name)
    check(resource['size'] == size and
          [(f['name'], f['type']) for f in resource['fields']] ==
          [(n, 'int16') for n in ('id', 'x', 'y', 'width', 'height')], 'Invalid LogRes fields')
    return verify_segment(debug, rows, linked, 17, 'LOG', 11)


def verify_animate_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 27, 'ANIMATE', 11)


def verify_river_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 24, 'RIVER', 23)


def verify_whoami_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 14, 'WHOAMI', 5)


def verify_rivmodel_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 23, 'RIVMODEL', 10)


def verify_travel_segment(debug, rows, linked):
    return verify_segment(debug, rows, linked, 26, 'TRAVEL', 61)


def verify_segment(debug, rows, linked, segment, module, expected):
    """Account for each scope and switch table without granting partial credit."""
    scopes = sorted((fn for fn in debug.indexed_functions if fn['segment'] == segment),
                    key=lambda fn: fn['offset'])
    _, length = debug.segments[segment]
    selected = [r for r in rows + linked if r['address'].startswith(f'{segment}:')]
    entries = {r['address']: r for r in selected}
    check(len(entries) == len(selected) == len(scopes) == expected, f'Incomplete {module} scope set')
    cursor = matched = verified = table_bytes = 0
    for fn in scopes:
        entry = entries.get(fn['address'])
        check(entry and fn['offset'] == cursor, f'Gap or overlap in {module}')
        body = entry.get('ne_code', entry)
        name = scope_name(fn)
        check(body['name'] == name and body['original_size'] == fn['size'],
              f'Incorrect {module} body')
        if body['exact']:
            matched += 1
            verified += fn['size']
        cursor += fn['size']
        table = entry.get('switch_tables')
        check((table is not None) == (
            name in (DEATH_PROC, EPITAPH_PROC, LOCAL_WND_PROC, RAFT_PROC, HUNT_RESULTS_PROC, SCORE_PROC) or
            name in SWITCHES or
            name in TRAVEL_TABLE_BYTES or name in TRADE_TABLE_BYTES or
            name in DIALOG_TABLES or name in STORE_TABLE_BYTES or name in SETUP_SWITCHES or
            name in (FILL_MESSAGE, TITLE_PROC, WHO_AM_I, WHO_AM_I_EXPLAIN)
        ), f'Missing or extra {module} table')
        if table is not None:
            if name in SETUP_SWITCHES:
                size = SETUP_SWITCHES[name][3]
            elif name in (WHO_AM_I, WHO_AM_I_EXPLAIN):
                size = 40 if name == WHO_AM_I else 32
            elif name in (DEATH_PROC, EPITAPH_PROC):
                size = 36 if name == DEATH_PROC else 32
            elif name in DIALOG_TABLES:
                size = 4 * len(DIALOG_TABLES[name][5])
            elif name == RAFT_PROC:
                size = 52
            elif name == LOCAL_WND_PROC:
                size = 116
            elif name == SCORE_PROC:
                size = 32
            elif name == HUNT_RESULTS_PROC:
                size = 28
            elif name == TITLE_PROC:
                size = TITLE_TABLE_BYTES
            elif name == FILL_MESSAGE:
                size = 4 * len(MESSAGE_TOKENS)
            else:
                size = (TRAVEL_TABLE_BYTES.get(name) or TRADE_TABLE_BYTES.get(name) or
                        STORE_TABLE_BYTES.get(name) or 2 * len(SWITCHES[name][2]))
            check(table['original_size'] == table['candidate_size'] == size,
                  f'Incorrect {module} table size')
            table_bytes += size
            cursor += size
    check(cursor == length, f'Incomplete {module} segment')
    return dict(scopes=len(scopes), matched_scopes=matched, verified_bytes=verified,
                scoped_bytes=length - table_bytes, table_bytes=table_bytes, segment_bytes=length)


def code_coverage(exe, rows, linked):
    """Count only disjoint, fully verified scopes in the original code segments."""
    debug, scopes, _ = linked_debug_index(bytes(exe))
    spans = sorted((fn['file_offset'], fn['file_offset'] + fn['size']) for fn in scopes)
    check(all(b <= c for (_, b), (c, _) in zip(spans, spans[1:])),
          'Overlapping top-level code scopes')
    selected = [(r['address'], r) for r in rows]
    selected.extend((r['address'], r['ne_code']) for r in linked)
    by_address = {a: r for a, r in selected}
    check(len(by_address) == len(selected), 'Double-counted EXE address')
    recovered = 0
    matched = 0
    for fn in scopes:
        row = by_address.pop(fn['address'], None)
        if row is None:
            continue
        check(row['original_size'] == fn['size'] and row['name'] == scope_name(fn),
              'Mismatched EXE scope')
        if row['exact']:
            matched += 1
            recovered += fn['size']
    check(not by_address, 'Unrecognized EXE scope')
    total = sum(size for _, size in debug.segments.values())
    scoped = sum(b-a for a, b in spans)
    return dict(top_level_scopes=len(scopes), matched_scopes=matched,
                code_bytes=total, scoped_bytes=scoped, unscoped_bytes=total-scoped,
                verified_bytes=recovered, unverified_bytes=total-recovered)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', type=Path, required=True, help='Borland 5.0 BCC.EXE (16-bit target)')
    parser.add_argument('--compiler-502', type=Path,
                        help='Use the verified Borland 5.02 BCC.EXE for five flag-testing units')
    parser.add_argument('--include-dir', type=Path,
                        help='Borland C++ 5.0 INCLUDE directory (default: sibling of BIN)')
    parser.add_argument('--source-dir', type=Path, help='Split Win16 sources (default: Git revision 3804a4e)')
    parser.add_argument('--original-dir', type=Path, default=ROOT/'Sample/Oregon Trail CD/OTWIN')
    parser.add_argument('--output-dir', type=Path, default=ROOT/'a/otwin16')
    args = parser.parse_args()
    compiler = args.compiler.resolve(strict=True)
    compiler_502 = args.compiler_502
    if compiler_502:
        compiler_502 = compiler_502.resolve(strict=True)
        verify_compiler_502(compiler_502)
    include_dir = (args.include_dir or compiler.parent.parent/'INCLUDE').resolve()
    if not (include_dir/'win16/windows.h').is_file():
        parser.error('Use --include-dir to select the BC5 INCLUDE tree with WIN16/WINDOWS.H')
    template_dir = (args.source_dir or historical_sources()).resolve(strict=True)
    headers, sdk_headers = {}, {}
    args.output_dir.mkdir(parents=True, exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix='bcc-', dir=args.output_dir.resolve()))
    exe = (args.original_dir/'OREGON.EXE').read_bytes()
    source_dir = stage_bc5(template_dir, folder/'src', exe)
    dll = (args.original_dir/'OREGONSP.DLL').read_bytes()
    report = dict(compiler_sha256=digest(compiler.read_bytes()), exe_sha256=digest(exe),
                  dll_sha256=digest(dll), builds={})
    if compiler_502:
        report['compiler_502_sha256'] = BC502_SHA256
    objects = {}
    groups = {}
    for unit, name, count in LINKED_FUNCTIONS:
        group = groups.setdefault(unit, {})
        check(name not in group and unit not in EXE_UNITS and unit != 'oregonsp',
              f'Duplicate or conflicting linked function {unit} {name}')
        group[name] = count
    for unit in [*EXE_UNITS, *groups, 'oregonsp']:
        source = unit_source(source_dir, unit).resolve(strict=True)
        flags = ['-c', '-a1', '-ml', '-v', '-O-', include_option(source_dir, include_dir, unit)]
        if unit == 'oregonsp':
            flags.append('-tWD')
        else:
            # The 286 target preserves a short conditional over a near JMP
            # and passes far constants as two word pushes in splash and the
            # event handlers. TRAVEL.CPP switches targets for those calls.
            use_286 = unit in ('oregon', 'evtbase', 'rndevent', 'river', 'rivmodel',
                               'dialognum', 'winpaint')
            flags.extend(['-tW', '-2' if use_286 else '-3'])
            if unit in SUBDIR_INCLUDES:
                flags.extend([f'-I{source_dir/SUBDIR_INCLUDES[unit]}', '-x-'])
            if unit == 'anirows':
                # Retain the stack slots for the Win16 clipping coordinates.
                flags.append('-r-')
            if unit == 'dialognum':
                # ANSI mode omits BC5's replacement inline for atoi.
                flags.append('-A')
            if unit in ('method', 'methodex', 'eventdlg',
                        'title', 'trade', 'otctrl', 'aniobj', 'score', 'death', 'legends', 'log', 'trvbox', 'travel', 'river',
                        'mainwin', 'options', 'oregon', 'rafting', 'winpaint',
                        'menus', 'guide', 'willvall', 'whoami', 'huntgame',
                        'gendlg', 'intro', 'welcome', 'strtdate'):
                flags.append('-x-')
            if unit == 'usergame':
                # Only InitGameData needs the earlier constructor ABI.
                flags.extend(['-RT-', '-V0'])
            if unit in ('evtbase', 'rndevent', 'winframe', 'rivmodel', 'trdmodel',
                        'startup', 'riverobj', 'loadsave', 'about'):
                # Use external vtables and the exception-free, 16-bit new ABI.
                flags.extend(['-RT-', '-V0', '-x-'])
        selected = compiler_502 if compiler_502 and unit in BC502_UNITS else compiler
        subprocess.run([selected, *flags, source], check=True, cwd=folder)
        obj = (folder/(unit+'.obj')).read_bytes()
        verify_unit_compiler(unit, obj, bool(compiler_502))
        # BC5 records nested includes in dependency COMENT records. Use the
        # files each unit actually compiled, including nested implementations.
        includes = set()
        for kind, record in omf_records(obj):
            if kind == 0x88 and record.startswith(b'\x00\xe9') and len(record) >= 7:
                dependency = Path(record[7:7+record[6]].decode('mbcs'))
                if dependency.is_relative_to(include_dir):
                    key = dependency.relative_to(include_dir).as_posix()
                    if key not in sdk_headers:
                        sdk_headers[key] = digest(dependency.read_bytes())
                elif dependency.suffix.lower() in ('.h', '.inl', '.cpp'):
                    if dependency.resolve() == source.resolve():
                        continue
                    path = dependency.resolve(strict=True)
                    check(path.is_relative_to(source_dir), f'Unexpected project include {path}')
                    key = path.relative_to(source_dir).as_posix()
                    includes.add(key)
                    if key not in headers:
                        headers[key] = digest((template_dir/key).read_bytes())
        compiler_hash = BC502_SHA256 if selected == compiler_502 else report['compiler_sha256']
        report['builds'][unit] = dict(compiler_sha256=compiler_hash,
                                      flags=flags, source_sha256=digest(unit_source(template_dir, unit).read_bytes()),
                                      obj_sha256=digest(obj), includes=sorted(includes))
        objects[unit] = obj
    db = BorlandDebug(exe)
    constants = {}
    for unit in MODULE_CONSTANTS:
        values = verify_module_constants(db, unit, objects[unit])
        check(constants.keys().isdisjoint(values), 'Duplicate module constant')
        constants.update(values)
    report['exe_constants'] = constants
    report['object_to_cd_names'] = {**MEMBER_PUBLICS, **EVENT_PUBLICS, RIVER_SETUP_OMF: RIVER_SETUP}
    print(f"EXE verified {len(constants)} named constants in compiler debug records")
    entry = compare_libmain(dll, objects.pop('oregonsp'))
    linked = []
    storage = []
    for unit, expected in groups.items():
        for result in compare_linked_unit(exe, objects.pop(unit), expected, storage):
            linked.append(dict(unit=unit, **result))
    rows = match_exe(exe, objects, storage)
    names = [r['name'] for r in rows] + [r['raw']['name'] for r in linked]
    check(len(names) == len(set(names)), 'Double-counted EXE function')
    # Check scope ownership before filtering out whole unmatched functions.
    coverage = code_coverage(exe, rows, linked)
    report['travel_segment'] = verify_travel_segment(db, rows, linked)
    report['usergame_segment'] = verify_usergame_segment(db, rows, linked)
    report['landmark_segment'] = verify_landmark_segment(db, rows, linked)
    report['usermsg_segment'] = verify_usermsg_segment(db, rows, linked)
    report['trvbox_segment'] = verify_trvbox_segment(db, rows, linked)
    report['rndevent_segment'] = verify_rndevent_segment(db, rows, linked)
    report['gendlg_segment'] = verify_gendlg_segment(db, rows, linked)
    report['mciwrap_segment'] = verify_mciwrap_segment(db, rows, linked)
    report['legends_segment'] = verify_legends_segment(db, rows, linked)
    report['oregon_segment'] = verify_segment(db, rows, linked, 34, 'OREGON', 41)
    report['about_segment'] = verify_segment(db, rows, linked, 3, 'ABOUT', 8)
    report['guide_segment'] = verify_segment(db, rows, linked, 22, 'GB', 3)
    report['willvall_segment'] = verify_segment(db, rows, linked, 31, 'WILLVALL', 1)
    report['death_segment'] = verify_segment(db, rows, linked, 30, 'DEATH', 2)
    report['store_segment'] = verify_store_segment(db, rows, linked)
    report['title_segment'] = verify_title_segment(db, rows, linked)
    report['trade_segment'] = verify_trade_segment(db, rows, linked)
    report['trdmodel_segment'] = verify_trdmodel_segment(db, rows, linked)
    report['loadsave_segment'] = verify_loadsave_segment(db, rows, linked)
    report['graves_segment'] = verify_graves_segment(db, rows, linked)
    report['log_segment'] = verify_log_segment(db, rows, linked)
    report['intro_segment'] = verify_segment(db, rows, linked, 2, 'INTRO', 5)
    report['welcome_segment'] = verify_segment(db, rows, linked, 13, 'WELCOME', 2)
    report['strtdate_segment'] = verify_segment(db, rows, linked, 15, 'STRTDATE', 2)
    report['whoami_segment'] = verify_whoami_segment(db, rows, linked)
    report['rivmodel_segment'] = verify_rivmodel_segment(db, rows, linked)
    report['animate_segment'] = verify_animate_segment(db, rows, linked)
    report['rafting_segment'] = verify_segment(db, rows, linked, 29, 'RAFTING', 13)
    report['river_segment'] = verify_river_segment(db, rows, linked)
    report['hunting_segment'] = verify_segment(db, rows, linked, 28, 'HUNTING', 30)
    report['otctrl_segment'] = verify_segment(db, rows, linked, 10, 'OTCTRL', 11)
    report['trvdlg_segment'] = verify_segment(db, rows, linked, 21, 'TRVDLG', 29)
    report['score_segment'] = verify_segment(db, rows, linked, 32, 'SCORE', 2)
    excluded = UNCREDITED - BC502_EXACT if compiler_502 else UNCREDITED
    wip = [r for r in linked if r['raw']['name'] in excluded]
    check({r['raw']['name'] for r in wip} == excluded and
          all(not r['ne_code']['exact'] for r in wip), 'Invalid work-in-progress scopes')
    linked = [r for r in linked if r['raw']['name'] not in excluded]
    stored = {i for s in storage for i in range(s['dgroup_offset'], s['dgroup_offset']+s['size'])}
    check(len(stored) == sum(s['size'] for s in storage), 'Overlapping DGROUP definitions')
    report.update(exe_storage=storage, exe_coverage=coverage, exe_functions=rows,
                  dll_libmain=entry, exe_linked=linked, exe_work_in_progress=wip, header_sha256=headers,
                  sdk_header_sha256=sdk_headers)
    path = folder/'match.json'
    path.write_text(json.dumps(report, indent=2)+'\n', encoding='utf-8')
    matched = [r for r in rows if r['exact']]
    for row in rows:
        if not row['exact']:
            print(f"{row['address']} {row['name']} differs at +{row['first_difference']:#x}")
    print(f"EXE verified {len(storage)} DGROUP definitions, {len(stored)} bytes outside code totals")
    print(f"EXE raw matches {len(matched)}/{len(rows)} selected functions, "
          f"{sum(r['original_size'] for r in matched)} bytes")
    for result in linked:
        print(f"EXE {result['raw']['name']} raw exact={result['raw']['exact']}, "
              f"original link context exact={result['ne_code']['exact']}")
    matched_linked = [r for r in linked if r['ne_code']['exact']]
    print(f"EXE original link context matches {len(matched_linked)}/{len(linked)}, "
          f"{sum(r['ne_code']['original_size'] for r in matched_linked)} bytes")
    for row in wip:
        result = row['ne_code']
        print(f"EXE WIP {row['address']} {result['name']} differs at "
              f"+{result['first_difference']:#x}. All {result['original_size']} bytes excluded.")
    print(f"DLL LibMain raw exact={entry['raw']['exact']}, "
          f"NE selector applied exact={entry['ne_code']['exact']}. Startup excluded.")
    print(f"EXE verified {coverage['matched_scopes']}/{coverage['top_level_scopes']} scopes, "
          f"{coverage['verified_bytes']}/{coverage['code_bytes']} code segment bytes")
    print(path)
    linked_exact = entry['ne_code']['exact'] and len(matched_linked) == len(linked)
    return 0 if len(matched) == len(rows) and linked_exact else 1


if __name__ == '__main__':
    raise SystemExit(main())
