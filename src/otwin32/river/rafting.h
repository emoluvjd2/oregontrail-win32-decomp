#ifndef OTWIN_RAFTING_H
#define OTWIN_RAFTING_H

#include <windows.h>

struct Image;
struct AnimationObject;

// RAFTING.H. The raft and three rocks share the offscreen drawing buffer.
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

#pragma pack(push, 1)
struct Rafting {
    HGLOBAL hImage[5];
    void* images[5];
    HGLOBAL hoffscreen;
    int little_raft_pos;
    DWORD cycle_tic;
    HGLOBAL hCliffs;
    void* cliffs;
    HGLOBAL hcliffbi;
    BITMAPINFO* cliffbi;
    DWORD cliff_tic;
    int cliff_frame;
    DWORD rock_time;
    int collision;
    HGLOBAL hCrash;
    void* crash;
    HDC raftDC;
    int raft_x;
    int start_animation;
    int animate;
    int raft_done;
    BYTE* offscreen;
    Image* background;
    AnimationObject* little_raft;
    AnimationObject* object[raft_num_objects];

    Rafting();
    ~Rafting();
    void RefreshObjects(HDC raftDC, int obj);
    void MoveRaft(HDC raftDC, int mouse_x);
    int MoveLittleRaft(HDC raftDC);
    void MoveCliffs(HDC raftDC);
    void AddRock();
    void MoveRocks(HDC raftDC);
    int CheckHit(HDC raftDC);
    int RaftMessageLoop(HWND hNonModalDlg);
};
#pragma pack(pop)

typedef char RaftingSizeCheck[sizeof(Rafting) == 0x8c ? 1 : -1];

void InitRaftDlg(HWND hDlg);
void PaintRaftDlg(HWND hDlg, Rafting* rafting);

#endif
