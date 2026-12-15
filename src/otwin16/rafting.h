#ifndef OTWIN16_RAFTING_H
#define OTWIN16_RAFTING_H

#include "oregon.h"
#include "animate.h"

// RAFTING.H. The raft moves horizontally while the cliffs and rocks
// scroll past it. The cliffs have their own bitmap and frame counter.
// The four moving objects share an offscreen buffer.
//
// RefreshObjects erases one old rectangle and composites the active
// objects in reverse array order. Slot zero draws the raft last.
// Each rock slot can be reused after its rock scrolls out of view.
// Widths, heights and positions are in pixels.

const int raft_back_width = 541;
const int raft_back_height = 384;
const int raft_back_x = 48;
const int raft_back_y = 15;
const unsigned int raft_trans_color = 23;
const unsigned int raft_num_objects = 4;
const int raft_max_frame_size = 30000;

const int raft = 0;
const int rock1 = 1;
const int rock2 = 2;
const int rock3 = 3;

class Rafting {
    friend int far pascal RaftDlgProc(HWND, unsigned short, unsigned short, long);
    unsigned int hImage[5];
    signed char huge *images[5];
    unsigned int hoffscreen;
    int little_raft_pos;
    unsigned long cycle_tic;
    unsigned int hCliffs;
    signed char huge *cliffs;
    unsigned int hcliffbi;
    tagBITMAPINFOHEADER *cliffbi;
    unsigned long cliff_tic;
    int cliff_frame;
    unsigned long rock_time;
    int collision;
    unsigned int hCrash;
    signed char huge *crash;
    HDC raftDC;
    int raft_x, start_animation, animate, raft_done;
    signed char huge *offscreen;
    Image *background;
    AnimationObject *little_raft, *object[raft_num_objects];

public:
    Rafting();
    ~Rafting();
    int RaftMessageLoop(HWND hNonModalDlg);
    void RefreshObjects(HDC raftDC, int obj);
    void MoveRaft(HDC raftDC, int mouse_x);
    int MoveLittleRaft(HDC raftDC);
    void MoveCliffs(HDC raftDC);
    void AddRock();
    void MoveRocks(HDC raftDC);
    int CheckHit(HDC raftDC);

    friend void InitRaftDlg(HWND);
    friend void PaintRaftDlg(HWND, Rafting *);
};
typedef char RaftSize[sizeof(Rafting) == 106 ? 1 : -1];

#endif
