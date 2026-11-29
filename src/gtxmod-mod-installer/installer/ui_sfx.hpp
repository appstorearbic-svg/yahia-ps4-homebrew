#ifndef GTXMOD_UI_SFX_HPP
#define GTXMOD_UI_SFX_HPP

namespace gtxsfx {

enum Kind {
    SFX_MOVE = 0,   // moving between options
    SFX_CLICK = 1,  // button press / confirm
    SFX_KEY = 2,    // keyboard letter
    SFX_BACK = 3    // back / delete letter
};

void init();
void play(Kind kind);
void shutdown();
void setEnabled(bool on);
bool isEnabled();

}

#endif
