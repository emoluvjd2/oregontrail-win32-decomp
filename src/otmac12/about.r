/* Dialog layouts shared by diskette 1.2 and demo 1.3. The captions come
   from the owner's copy. Only the version label changes between them. */
#include "captions.r"

#define aboutDialog     2001
#define nameDialog      2006
#define startupDialog   2101
#define aboutPicture    256

/* Each item begins with an empty control handle and a rectangle in
   dialog coordinates. The high bit disables clicks. Pictures store
   the length of the resource ID where a control stores a text length. */
type 'DITL' {
    integer = $$CountOf(Items) - 1;
    array Items {
        longint = 0;
        rect;
        switch {
            case Button:
                key byte = 4;
                pstring;
            case Label:
                key byte = 136;
                pstring;
            case EditText:
                key byte = 16;
                pstring;
            case Picture:
                key byte = 64;
                byte = 2;
                integer;
            case FixedPicture:
                key byte = 192;
                byte = 2;
                integer;
            case ClickArea:
                key byte = 0;
                byte = 0;
            case DrawArea:
                key byte = 128;
                byte = 0;
        };
        align word;
    };
};

/* SetupInfo supplies the phone number in item 6. SetAboutRegistration
   fills items 7 through 10 in both the About and startup dialogs. */
resource 'DITL' (aboutDialog, purgeable) {{
    {170, 270, 190, 350}, Button {okText};
    {  5,   5,  59, 214}, Picture {aboutPicture};
    {  2, 260,  18, 365}, Label {titleText};
    { 19, 261,  35, 375}, Label {versionText};
    { 36, 230,  52, 379}, Label {copyrightText};
    { 53, 252,  69, 365}, Label {""};
    { 80, 210,  96, 309}, Label {""};
    {100, 220, 116, 398}, Label {""};
    {117, 220, 133, 398}, Label {""};
    {134, 220, 150, 398}, Label {""};
    { 65, 211,  84, 397}, ClickArea {};  /* Register a demo copy. */
    { 60,  15,  76, 140}, Label {panelText};
    { 77,  10, 192, 200}, DrawArea {};   /* Credits or system information. */
    { 67,   5, 197, 205}, DrawArea {}    /* Frame around the panel. */
}};

/* PersonalizeDialog reads the owner's name and organization from
   items 10 and 11. Item 7 exits without writing the registration. */
resource 'DITL' (nameDialog, purgeable) {{
    {169, 229, 189, 309}, Button {okText};
    {  5,   5,  59, 214}, Picture {aboutPicture};
    {  2, 260,  18, 367}, Label {titleText};
    { 19, 261,  35, 375}, Label {versionText};
    { 36, 230,  52, 379}, Label {copyrightText};
    { 53, 252,  69, 365}, Label {""};
    {169,  91, 189, 171}, Button {quitText};
    { 79,  83,  97, 317}, Label {namePrompt};
    {109,  56, 125, 100}, Label {nameLabel};
    {111, 116, 127, 323}, EditText {""};
    {136, 116, 152, 323}, EditText {""}
}};

/* Startup has no OK button. Its zero-size user item keeps the
   picture and registration fields at the same item numbers. */
resource 'DITL' (startupDialog, purgeable) {{
    {  0,   0,   0,   0}, DrawArea {};
    {  5,   5,  59, 214}, FixedPicture {aboutPicture};
    {  2, 260,  18, 365}, Label {titleText};
    { 19, 261,  35, 375}, Label {versionText};
    { 36, 230,  52, 379}, Label {copyrightText};
    { 53, 252,  69, 365}, Label {""};
    { 80, 107,  96, 208}, Label {""};
    {100, 117, 116, 295}, Label {""};
    {117, 117, 133, 295}, Label {""};
    {134, 117, 150, 295}, Label {""}
}};

/* Dialog Manager color table. Each part has a color number followed
   by red, green and blue intensities, each in the range 0..65535. */
type 'dctb' {
    longint = 0;                       /* Color table seed. */
    integer = 0;                       /* No special flags. */
    integer = $$CountOf(Colors) - 1;    /* Index of the last color. */
    wide array Colors {
        integer content, frame, text, highlight, titleBar;
        unsigned integer;
        unsigned integer;
        unsigned integer;
    };
};

#define black 0, 0, 0
#define white 65535, 65535, 65535
#define dialogColors { content, white; frame, black; text, black; \
                       highlight, black; titleBar, white }

resource 'dctb' (aboutDialog)   { dialogColors };
resource 'dctb' (nameDialog)    { dialogColors };
resource 'dctb' (startupDialog) { dialogColors };

/* One entry per DITL item, in the same order. No item overrides the
   standard appearance, so there is no separate style record to find. */
type 'ictb' {
    wide array {
        integer standard;   /* Item flags. */
        integer = 0;        /* Offset to additional style or color data. */
    };
};

/* Items 1 to 6 are the button or blank placeholder, picture, title,
   version, copyright and phone number. The four registration fields
   in About and startup occupy the same slots in both lists. */
#define headingStyles       standard; standard; standard; standard; standard; standard
#define registrationStyles  standard; standard; standard; standard

resource 'ictb' (aboutDialog) {{
    headingStyles;
    registrationStyles;
    standard; standard; standard; standard  /* Click area, label, panel and frame. */
}};

resource 'ictb' (nameDialog) {{
    headingStyles;
    standard; standard; standard;           /* Quit button, prompt and label. */
    standard; standard                      /* Name and organization. */
}};

resource 'ictb' (startupDialog) {{
    headingStyles;
    registrationStyles
}};

/* Resorcerer saves the dialog's font, editing grid and item categories
   in an uppercase DLGX resource. The game uses the rectangles in DITL
   for the actual control positions. The grid only guides the editor. */
type 'DLGX' {
    pstring[63];                   /* Font name, including a length byte. */
    integer;                       /* Point size. */
    fill byte[4];                  /* Two unused font settings. */
    integer = 0;                   /* Alert subtype, unused for dialogs. */
    point;                         /* Grid spacing in pixels. */
    fill byte[4];                  /* Reserved by the editor. */
    integer = $$CountOf(Items);    /* DITL stores one less than this. */
    wide array Items {
        integer okButton = 0, otherButton = 2, staticText = 6,
                editableText = 7, pictureItem = 9, userItem = 10;
        integer = 0;               /* No item flags. */
        integer = 0;               /* These categories have no extra value. */
        fill byte[6];
    };
};

#define editingGrid     {4, 4}
#define dialogSettings  "Chicago", 12, editingGrid

/* The item categories follow DITL order. A user item can act as a
   click target or a drawing area. The distinction lives in DITL. */
resource 'DLGX' (aboutDialog) {
    dialogSettings, {
        okButton; pictureItem; staticText; staticText; staticText; staticText;
        staticText; staticText; staticText; staticText;
        userItem; staticText; userItem; userItem
    }
};
resource 'DLGX' (nameDialog) {
    dialogSettings, {
        okButton; pictureItem; staticText; staticText; staticText; staticText;
        otherButton; staticText; staticText; editableText; editableText
    }
};
resource 'DLGX' (startupDialog) {
    dialogSettings, {
        userItem; pictureItem; staticText; staticText; staticText; staticText;
        staticText; staticText; staticText; staticText
    }
};
