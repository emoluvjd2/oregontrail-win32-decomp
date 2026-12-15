void near _setupio(void);

// Borland's dispatcher reads an offset for near calls. BCC5's startup
// pragma would add a far address relocation even for a near procedure.
struct NearInitializer {
    unsigned char callType;
    unsigned char priority;
    void (near *procedure)(void);
    unsigned selector;
};

struct NearInitializer ioInitializer = { 0, 2, _setupio, 0 };
