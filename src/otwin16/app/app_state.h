#ifndef OTWIN16_APP_STATE_H
#define OTWIN16_APP_STATE_H
// The title dialog skips the opening animation after the score screen.
enum AppState {
    no_state, splash_state, title_state, welcome_state, whoami_state, startdate_state,
    store_state, travel_state, hunt_state, raft_state, edit_state, willvall_state,
    score_state, death_state
};

#endif
