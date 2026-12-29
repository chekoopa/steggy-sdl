#include "game_settings.h"
#include "UiWidgets.h"
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
void expect(bool v, const char* message) { if (!v) { throw std::runtime_error(message); } }
struct Listener : Sexy::SliderListener, Sexy::CheckboxListener {
    unsigned sliderCalls = 0, checkCalls = 0;
    double value = -1;
    bool checked = false;
    void SliderVal(int, double v) override { ++sliderCalls; value = v; }
    void CheckboxChecked(int, bool v) override { ++checkCalls; checked = v; }
};
void controls()
{
    Listener listener;
    Sexy::Slider slider(nullptr,nullptr,{0,0,96,5},{0,0,14,15},0,listener);
    slider.Resize(0,0,188,32); slider.SetValue(0.5); slider.mIsDown = true;
    slider.MouseDown(90,16,0,1); // Thumb begins at 87: retain the three-pixel grab offset.
    slider.MouseMove(177,16);
    expect(slider.value() == 1 && listener.sliderCalls == 1 && listener.value == 1,"Thumb drag lost the grab offset");
    slider.MouseMove(-100,16);
    expect(slider.value() == 0 && listener.sliderCalls == 2,"Captured drag did not clamp outside the track");
    slider.mIsDown = false; slider.MouseMove(177,16);
    expect(slider.value() == 0 && listener.sliderCalls == 2,"Focus cancellation kept dragging");
    slider.MouseDown(94,16,0,1);
    expect(slider.value() == 0.5 && listener.sliderCalls == 2,"Track click did not defer notification until release");
    slider.MouseUp(94,16,0,1);
    expect(listener.sliderCalls == 3 && listener.value == 0.5,"Slider release did not commit its value");
    Sexy::Checkbox checkbox(nullptr,nullptr,{0,0,20,20},0,listener);
    checkbox.MouseDown(1,1,0,1);
    expect(checkbox.checked() && listener.checked && listener.checkCalls == 1,"Checkbox did not toggle on press");
    checkbox.MouseUp(100,100,0,1);
    expect(listener.checkCalls == 1 && checkbox.checked(),"Checkbox toggled on release instead of press");
}
}
int main(int argc, char** argv)
{
    try {
        expect(argc == 2,"Expected build directory");
        const auto path = std::filesystem::u8path(argv[1])/"settings-test.ini";
        std::filesystem::remove(path);
        auto s = loadGameSettings(path);
        expect(s.musicVolume == 0.85 && s.soundVolume == 0.85 && !s.fullscreen && !s.customCursors && !s.dangerLineShake,"Settings defaults differ");
        s = {0.25,1,true,true,true}; saveGameSettings(path,s);
        auto loaded = loadGameSettings(path);
        expect(loaded.musicVolume == 0.25 && loaded.soundVolume == 1 && loaded.fullscreen && loaded.customCursors && loaded.dangerLineShake,"Settings did not round-trip");
        s = {0,0.125,false,false}; saveGameSettings(path,s); loaded = loadGameSettings(path);
        expect(loaded.musicVolume == 0 && loaded.soundVolume == 0.125 && !loaded.fullscreen && !loaded.customCursors && !loaded.dangerLineShake,"Replacing settings failed");
        try { auto bad = s; bad.musicVolume = 2; saveGameSettings(path,bad); throw std::runtime_error("Invalid volume saved"); }
        catch (const std::invalid_argument&) {}
        expect(loadGameSettings(path).soundVolume == 0.125,"Invalid settings overwrote the old file");
        for (const char* text : {"music=nan\n","sound=1.5\n","fullscreen=yes\n","music=0.5garbage\n","danger_line_shake=yes\n","danger_line_shake=2\n"}) {
            { std::ofstream out(path); out << text; }
            bool rejected = false;
            try { loadGameSettings(path); } catch (const std::exception&) { rejected = true; }
            expect(rejected,"Malformed preference was accepted");
        }
        { std::ofstream out(path); out << "music=0.5\r\nfuture_setting=1\r\n"; }
        expect(loadGameSettings(path).musicVolume == 0.5 && !loadGameSettings(path).dangerLineShake,"Legacy settings, CRLF or future preferences were not supported");
        std::filesystem::remove(path); controls();
        std::cout << "Settings persistence, slider capture and checkbox press passed\n";
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
