/* First-use registration as described by Personalize in about.c.
   The initial strings are inferred. Rez replaces this form with the
   owner's own record before the application is distributed. */
type 'MECC' (4) {
#ifndef EARLY
    pstring[31];    /* Caption */
#endif
    pstring[31];    /* Owner */
    pstring[31];    /* Organization */
    pstring[31];    /* Extra text or serial number */
#ifdef EARLY
    longint personalizedCopy = 0xe3;
#else
    longint personalizedCopy = 0x4f524790;  /* ORG followed by the format byte */
#endif
};

resource 'MECC' (4) {
#ifndef EARLY
    "",
#endif
    "", "", "", personalizedCopy
};
