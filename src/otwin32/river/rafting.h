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

// The small progress marker has its own sprite sheet. It does not
// participate in collisions with the four objects on the river.
enum RaftObject { raft, rock1, rock2, rock3, raft_marker };

struct Rafting {
    HGLOBAL hImage[raft_marker + 1];
    void* images[raft_marker + 1];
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
    int RaftMessageLoop(HWND hNonModalDlg);
    void RefreshObjects(HDC raftDC, int obj);
    void MoveRaft(HDC raftDC, int mouse_x);
    int MoveLittleRaft(HDC raftDC);
    void MoveCliffs(HDC raftDC);
    void AddRock();
    void MoveRocks(HDC raftDC);
    int CheckHit(HDC raftDC);
};

void InitRaftDlg(HWND hDlg);
void PaintRaftDlg(HWND hDlg, Rafting* rafting);

#endif
