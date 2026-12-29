#include "tutorial_flow.h"
#include <stdexcept>

TutorialFlow::TutorialFlow(int state) : state_(state)
{
    if (state < 0 || state > 111) { throw std::invalid_argument("Invalid Tutorial state"); }
}

bool TutorialFlow::button(int id)
{
    if (id < 1000) {
        if (state_ >= 111) { return false; }
        if (state_ == 44) { clearGame336_ = true; }
        ++state_; delay_ = 25; return true;
    }
    switch (id) {
    case 1000: state_ = 50; return true;
    case 1001: state_ = 66; return true;
    case 1002: state_ = 79; return true;
    case 1003: state_ = 99; return true;
    default: return false;
    }
}

bool TutorialFlow::commitEntry(int state, Entry entry)
{
    if (state != state_ || entered_ == state_ || delay_ > 0) { return false; }
    entered_ = state_; waitForGame_ = entry.waitForGame;
    if (state_ == 0) { countdown_ = 50; }
    return true;
}

TutorialUpdate TutorialFlow::update(TutorialObservations& o, const Enter& enter)
{
    TutorialUpdate result;
    if (state_ != entered_) {
        if (delay_ > 0) { --delay_; }
        else {
            if (!enter) { result.entryRequested = state_; return result; }
            const auto entry = enter(state_,o);
            if (!entry) { result.entryRequested = state_; return result; }
            commitEntry(state_,*entry);
        }
    }
    result.clearGame336 = clearGame336_; clearGame336_ = false;
    if (countdown_ > 0) { --countdown_; }
    const auto advance = [&] { if (button(0)) { ++result.advances; } };
    const auto zeroRate = [&] { result.game616Field28 = 0; };
    const auto down = [&](float amount) { result.gridY = o.gridY+amount; if (*result.gridY > -11) { result.gridY = -11; } };
    switch (state_) {
    case 0: if (countdown_ == 0) { state_ = 1; ++result.advances; } break;
    case 12: if (o.gridBottom > -40) { result.gridY = o.gridY-3; } break;
    case 13: result.clearGrid = true; result.gridY = -30; break;
    case 14: case 15: zeroRate(); down(1); break;
    case 16: case 21: {
        const int phase = state_; zeroRate();
        if (o.gridLastRow > 8) { advance(); }
        // These are independent native tests: two advances in one tick are
        // intentional if both the last-row threshold and cell check trigger.
        if (!(phase == 16 ? o.grid1632 : o.grid2028)) { advance(); }
        down(1); break;
    }
    case 17: case 18: case 19: case 24: case 30:
        zeroRate(); if (o.gridY > -355) { result.gridY = o.gridY-1; } break;
    case 20: case 23: case 25: case 26: case 29: zeroRate(); down(1); break;
    case 22: zeroRate(); if (o.gridY > -355) { result.gridY = -355; } break;
    case 27: zeroRate(); if (!o.grid1632) { advance(); } down(1); break;
    case 28: zeroRate(); if (o.game92Object12Object8) { advance(); } down(1); break;
    case 31: case 32: case 33: case 34: case 35: case 36: case 37: zeroRate(); down(2); break;
    case 38: zeroRate(); if (o.gridY > -500) { result.gridY = o.gridY-3; } break;
    case 39: zeroRate(); if (o.bonusMask&1) { advance(); } down(2); break;
    case 40: case 41: case 42: zeroRate(); down(2); break;
    case 43: zeroRate(); if (o.dangerTicks > 30) { advance(); } down(2); break;
    case 45: zeroRate(); if (o.gameOver305 == 1 && o.gameOverAlpha > 50) { advance(); } break;
    case 50: case 66: case 79:
        if (entered_ == state_) { advance(); } else { delay_ = 0; } break;
    case 51: case 52: case 53: case 55: case 56: case 58: case 59: case 60: case 61: case 63:
        zeroRate(); break;
    case 54:
        result.game616Field28 = o.gridBottom > 250 ? 0 : 0.04f;
        if (o.game180 > 3) { advance(); } break;
    case 57:
        zeroRate(); if (o.whirleyCount > 0 && o.firstWhirleyY < 380) { advance(); result.kroneyDuration = 100000; } break;
    case 62:
        zeroRate(); if (o.gridBottom > 350) { result.gridY = o.gridY-1; }
        if (o.whirleyCount == 0) { advance(); } break;
    case 72: if (o.remaining920 < 4) { advance(); } break;
    case 74: if (o.remaining920 > 4) { advance(); } break;
    case 93: if (o.museumOpen) { advance(); } break;
    case 98: if (waitForGame_ && !o.museumOpen) { advance(); } break;
    case 99: delay_ = 0; if (entered_ == 99) { advance(); } break;
    case 103: if (o.game180 > 3) { advance(); } break;
    default: break;
    }
    result.clearGame336 = result.clearGame336 || clearGame336_; clearGame336_ = false;
    return result;
}
