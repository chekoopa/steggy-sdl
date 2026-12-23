#include "stomped_picker.h"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

StompedPicker::StompedPicker(SDL_Renderer* renderer, const StompedCatalog& catalog,
    IntroMenuState& state, const SdlUiFont& tiny, const SdlUiFont& emptyFont, std::string emptyLabel)
    : catalog_(catalog), state_(state), tiny_(tiny), emptyFont_(emptyFont), emptyLabel_(std::move(emptyLabel))
{
    if (catalog.sets.size() > std::size_t(std::numeric_limits<int>::max() / 120)) {
        throw std::runtime_error("Stomped catalog is too large for the UI");
    }
    Resize(330, 130, 250, 270);
    for (const auto& set : catalog.sets) {
        thumbnails_.push_back(std::make_unique<UiImage>(renderer, set.thumbnail));
    }
}

void StompedPicker::Draw(Sexy::Graphics* graphics)
{
    graphics->ClipRect(0, 0, mWidth, mHeight);
    graphics->SetColor({40,54,23,255});
    graphics->FillRect(0, 0, mWidth, mHeight);
    if (catalog_.sets.empty()) {
        graphics->SetColor({255,255,255,255});
        graphics->SetFont(&emptyFont_);
        graphics->DrawString(emptyLabel_, 30, mHeight / 2 - 10 + emptyFont_.GetAscent());
    }
    for (std::size_t i = 0; i < catalog_.sets.size(); ++i) {
        const int x = 10 + int(i % 2) * 120;
        const int y = 12 + int(i / 2) * 120 - scroll_;
        if (state_.stompedSet() == i) {
            graphics->SetColor({172,120,1,255});
            graphics->FillRect(x - 5, y - 2, 118, 118);
            graphics->SetColor({86,60,1,255});
            graphics->FillRect(x - 3, y, 114, 114);
        }
        thumbnails_[i]->draw(*graphics, x, y + 3);
        graphics->SetColor({255,255,255,255});
        graphics->SetFont(&tiny_);
        graphics->DrawString(catalog_.sets[i].name, x + 50 - tiny_.StringWidth(catalog_.sets[i].name) / 2,
            y + 108 + tiny_.GetAscent());
    }
}

void StompedPicker::MouseDown(int x, int y, int button, int)
{
    if (button != 0 || x < 10 || y + scroll_ < 5) { return; }
    const int column = (x - 10) / 120;
    if (column > 1 || (x - 10) % 120 > 110 || (y + scroll_ - 5) % 120 > 105) { return; }
    const auto index = std::size_t((y + scroll_ - 5) / 120) * 2 + std::size_t(column);
    state_.chooseStompedSet(index);
}

void StompedPicker::MouseWheel(int steps)
{
    const int contentHeight = int((catalog_.sets.size() + 1) / 2) * 120 + 70;
    scroll_ = std::clamp(scroll_ - std::clamp(steps, -100, 100) * (mHeight / 5),
        0, std::max(0, contentHeight - mHeight));
}
