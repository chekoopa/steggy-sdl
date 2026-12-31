#pragma once
// Numeric rules extracted statically from 2.71 PE tables 0x52B1C0 / 0x52B108.
// Each table has 15 fossils x 3 parts; pointer46 is an empty sentinel.
namespace fossil_round_data {
struct Rule { int width; unsigned colors; int eggWidth,rows; unsigned bonus; int kroney,x,y; FossilSetup setup; float speed,speedUp; };
inline constexpr Rule strategic[45] = {
    {288,4,4,5,1,50,3,4,FossilSetup::Pipe,.02f,.01f}, // 1: TRILOBYTE1, VA 0x004F84C0
    {288,4,4,7,0,40,3,3,FossilSetup::Pipe,.02f,.01f}, // 2: TRILOBYTE2, VA 0x004F8470
    {256,4,0,6,0,30,2,2,FossilSetup::Fill,.02f,.01f}, // 3: TRILOBYTE3, VA 0x004F8428
    {320,4,5,5,1,50,4,4,FossilSetup::Pipe,.02f,.01f}, // 4: BRACHIOPOD1, VA 0x004F83D0
    {320,4,5,7,0,40,4,4,FossilSetup::Pipe,.02f,.01f}, // 5: BRACHIOPOD2, VA 0x004F8380
    {320,5,5,6,0,30,4,4,FossilSetup::Pipe,.02f,.01f}, // 6: BRACHIOPOD3, VA 0x004F8330
    {304,4,1,9,1,50,4,6,FossilSetup::InvertedTriangle,.02f,.01f}, // 7: AMMONITE1, VA 0x004F82D0
    {304,5,6,7,0,45,3,4,FossilSetup::Pipe,.02f,.01f}, // 8: AMMONITE2, VA 0x004F8280
    {304,5,6,9,0,40,2,5,FossilSetup::Pipe,.02f,.01f}, // 9: AMMONITE3, VA 0x004F8230
    {336,5,6,7,1,50,4,6,FossilSetup::Pipe,.02f,.01f}, // 10: CRINOID1, VA 0x004F81D8
    {368,5,3,9,0,45,5,5,FossilSetup::InvertedTriangle,.02f,.01f}, // 11: CRINOID2, VA 0x004F8180
    {320,5,7,9,0,40,2,5,FossilSetup::Pipe,.02f,.01f}, // 12: CRINOID3, VA 0x004F8130
    {336,4,0,6,1,30,3,5,FossilSetup::Fill,.02f,.01f}, // 13: COELACANTH1, VA 0x004F80E0
    {368,4,0,7,0,25,3,5,FossilSetup::Fill,.02f,.01f}, // 14: COELACANTH2, VA 0x004F8098
    {336,5,0,6,0,40,4,4,FossilSetup::Fill,.02f,.01f}, // 15: COELACANTH3, VA 0x004F8050
    {368,5,3,9,0,50,3,5,FossilSetup::InvertedTriangle,.02f,.01f}, // 16: DIMETRODON1, VA 0x004F7FF8
    {384,6,5,7,0,25,5,6,FossilSetup::Pipe,.02f,.01f}, // 17: DIMETRODON2, VA 0x004F7FA8
    {368,6,3,9,0,40,3,6,FossilSetup::Triangle,.02f,.01f}, // 18: DIMETRODON3, VA 0x004F7F50
    {368,5,7,9,0,30,4,5,FossilSetup::Pipe,.02f,.01f}, // 19: PLATEOSAURUS1, VA 0x004F7EF8
    {384,6,5,8,0,25,3,5,FossilSetup::Pipe,.02f,.01f}, // 20: PLATEOSAURUS2, VA 0x004F7EA0
    {368,6,5,9,0,20,3,4,FossilSetup::Pipe,.02f,.01f}, // 21: PLATEOSAURUS3, VA 0x004F7E48
    {288,6,6,8,0,50,2,5,FossilSetup::Pipe,.02f,.01f}, // 22: ARCHAEOPTERYX1, VA 0x004F7DF0
    {384,5,5,8,0,45,5,6,FossilSetup::InvertedTriangle,.02f,.01f}, // 23: ARCHAEOPTERYX2, VA 0x004F7D98
    {352,6,5,9,0,40,5,5,FossilSetup::Triangle,.02f,.01f}, // 24: ARCHAEOPTERYX3, VA 0x004F7D40
    {384,6,7,8,0,45,2,5,FossilSetup::Pipe,.02f,.01f}, // 25: PARASAUROLOPHUS1, VA 0x004F7CE8
    {416,5,5,8,0,35,2,5,FossilSetup::InvertedTriangle,.02f,.01f}, // 26: PARASAUROLOPHUS2, VA 0x004F7C88
    {368,6,3,9,0,45,5,8,FossilSetup::Triangle,.02f,.01f}, // 27: PARASAUROLOPHUS3, VA 0x004F7C28
    {432,6,8,8,0,45,4,7,FossilSetup::Pipe,.02f,.01f}, // 28: BRONTOSAURUS1, VA 0x004F7BD0
    {432,6,8,8,0,35,5,7,FossilSetup::Pipe,.02f,.01f}, // 29: BRONTOSAURUS2, VA 0x004F7B78
    {432,7,3,9,0,45,4,7,FossilSetup::InvertedTriangle,.02f,.01f}, // 30: BRONTOSAURUS3, VA 0x004F7B20
    {416,6,4,8,0,45,5,7,FossilSetup::Triangle,.02f,.01f}, // 31: ANKYLOSAURUS1, VA 0x004F7AC8
    {400,7,1,10,0,45,5,7,FossilSetup::InvertedTriangle,.02f,.01f}, // 32: ANKYLOSAURUS2, VA 0x004F7A70
    {448,7,7,10,0,50,7,7,FossilSetup::Pipe,.02f,.01f}, // 33: ANKYLOSAURUS3, VA 0x004F7A18
    {448,7,7,8,0,45,5,5,FossilSetup::Pipe,.02f,.01f}, // 34: PTERANODON1, VA 0x004F79C8
    {432,7,5,7,0,45,5,6,FossilSetup::Triangle,.02f,.01f}, // 35: PTERANODON2, VA 0x004F7970
    {432,6,0,6,0,50,3,5,FossilSetup::Fill,.02f,.01f}, // 36: PTERANODON3, VA 0x004F7928
    {416,7,7,8,0,35,6,6,FossilSetup::Pipe,.02f,.01f}, // 37: STEGOSAURUS1, VA 0x004F78D0
    {432,7,2,10,0,45,3,6,FossilSetup::InvertedTriangle,.02f,.01f}, // 38: STEGOSAURUS2, VA 0x004F7878
    {432,7,7,10,0,50,6,5,FossilSetup::Pipe,.02f,.01f}, // 39: STEGOSAURUS3, VA 0x004F7820
    {416,7,8,7,0,50,4,6,FossilSetup::Pipe,.02f,.01f}, // 40: TRICERATOPS1, VA 0x004F77C8
    {448,8,3,9,0,50,3,6,FossilSetup::Triangle,.02f,.01f}, // 41: TRICERATOPS2, VA 0x004F7770
    {448,7,7,10,0,50,4,5,FossilSetup::Pipe,.02f,.01f}, // 42: TRICERATOPS3, VA 0x004F7718
    {416,8,8,7,0,80,3,6,FossilSetup::Pipe,.02f,.01f}, // 43: TYRANNOSAURUS1, VA 0x004F76C0
    {368,10,1,10,0,90,4,8,FossilSetup::Triangle,.02f,.01f}, // 44: TYRANNOSAURUS2, VA 0x004F7660
    {432,9,4,10,0,200,5,7,FossilSetup::InvertedTriangle,.02f,.01f}, // 45: TYRANNOSAURUS3, VA 0x004F7600
};
inline constexpr Rule panic[45] = {
    {288,3,4,5,1,20,3,4,FossilSetup::Pipe,0.02f,0.04f}, // 1: TRILOBYTE1, VA 0x004F9970
    {288,3,4,7,0,15,3,3,FossilSetup::Pipe,0.02f,0.04f}, // 2: TRILOBYTE2, VA 0x004F9900
    {256,4,0,6,0,20,2,2,FossilSetup::Fill,0.02f,0.04f}, // 3: TRILOBYTE3, VA 0x004F9898
    {320,4,5,5,1,30,4,4,FossilSetup::Pipe,0.03f,0.04f}, // 4: BRACHIOPOD1, VA 0x004F9820
    {320,4,5,7,0,30,4,4,FossilSetup::Pipe,0.03f,0.04f}, // 5: BRACHIOPOD2, VA 0x004F97B0
    {320,4,3,6,0,20,4,4,FossilSetup::Triangle,0.03f,0.03f}, // 6: BRACHIOPOD3, VA 0x004F9738
    {304,4,1,9,1,30,4,6,FossilSetup::InvertedTriangle,0.02f,0.03f}, // 7: AMMONITE1, VA 0x004F96B8
    {304,5,5,7,0,45,3,4,FossilSetup::Pipe,0.02f,0.03f}, // 8: AMMONITE2, VA 0x004F9648
    {304,5,6,9,0,40,2,5,FossilSetup::Pipe,0.02f,0.02f}, // 9: AMMONITE3, VA 0x004F95D8
    {336,4,6,7,1,40,4,6,FossilSetup::Pipe,0.04f,0.03f}, // 10: CRINOID1, VA 0x004F9560
    {368,4,3,9,0,45,5,5,FossilSetup::InvertedTriangle,0.04f,0.03f}, // 11: CRINOID2, VA 0x004F94E8
    {320,5,7,9,0,40,2,5,FossilSetup::Pipe,0.02f,0.02f}, // 12: CRINOID3, VA 0x004F9478
    {336,4,4,6,1,30,3,5,FossilSetup::Pipe,0.06f,0.03f}, // 13: COELACANTH1, VA 0x004F93F8
    {368,4,0,7,0,25,3,5,FossilSetup::Fill,0.03f,0.03f}, // 14: COELACANTH2, VA 0x004F9390
    {336,4,0,6,0,15,4,4,FossilSetup::Fill,0.02f,0.02f}, // 15: COELACANTH3, VA 0x004F9328
    {368,5,3,9,0,40,3,5,FossilSetup::InvertedTriangle,0.02f,0.02f}, // 16: DIMETRODON1, VA 0x004F92B0
    {384,5,5,7,0,25,5,6,FossilSetup::Pipe,0.02f,0.02f}, // 17: DIMETRODON2, VA 0x004F9240
    {368,4,3,9,0,25,3,6,FossilSetup::Triangle,0.04f,0.04f}, // 18: DIMETRODON3, VA 0x004F91C8
    {368,5,7,9,0,30,4,5,FossilSetup::Pipe,0.02f,0.02f}, // 19: PLATEOSAURUS1, VA 0x004F9150
    {384,4,5,8,0,12,3,5,FossilSetup::Pipe,0.06f,0.02f}, // 20: PLATEOSAURUS2, VA 0x004F90D8
    {368,6,5,8,0,30,3,6,FossilSetup::Pipe,0.02f,0.02f}, // 21: PLATEOSAURUS3, VA 0x004F9060
    {304,6,6,8,0,50,2,5,FossilSetup::Pipe,0.02f,0.02f}, // 22: ARCHAEOPTERYX1, VA 0x004F8FE8
    {384,5,5,8,0,45,5,6,FossilSetup::InvertedTriangle,0.01f,0.02f}, // 23: ARCHAEOPTERYX2, VA 0x004F8F70
    {368,6,5,7,0,40,5,5,FossilSetup::Triangle,0.02f,0.02f}, // 24: ARCHAEOPTERYX3, VA 0x004F8EF8
    {384,5,7,8,0,45,2,5,FossilSetup::Pipe,0.04f,0.02f}, // 25: PARASAUROLOPHUS1, VA 0x004F8E80
    {416,5,5,7,0,40,2,5,FossilSetup::InvertedTriangle,0.01f,0.02f}, // 26: PARASAUROLOPHUS2, VA 0x004F8E00
    {400,6,2,9,0,40,5,8,FossilSetup::Triangle,0.01f,0.02f}, // 27: PARASAUROLOPHUS3, VA 0x004F8D80
    {432,5,6,8,0,40,4,7,FossilSetup::Pipe,0.015f,0.015f}, // 28: BRONTOSAURUS1, VA 0x004F8D08
    {432,4,8,8,0,40,5,7,FossilSetup::Pipe,0.035f,0.03f}, // 29: BRONTOSAURUS2, VA 0x004F8C90
    {432,6,3,9,0,45,4,7,FossilSetup::InvertedTriangle,0.01f,0.01f}, // 30: BRONTOSAURUS3, VA 0x004F8C18
    {432,5,3,8,0,40,5,7,FossilSetup::Triangle,0.01f,0.01f}, // 31: ANKYLOSAURUS1, VA 0x004F8BA0
    {400,6,1,10,0,45,5,7,FossilSetup::InvertedTriangle,0.01f,0.01f}, // 32: ANKYLOSAURUS2, VA 0x004F8B28
    {448,4,5,8,0,50,7,5,FossilSetup::InvertedTriangle,0.04f,0.03f}, // 33: ANKYLOSAURUS3, VA 0x004F8AB0
    {448,6,5,8,0,15,5,5,FossilSetup::Pipe,0.02f,0.01f}, // 34: PTERANODON1, VA 0x004F8A40
    {416,6,4,7,0,35,5,6,FossilSetup::Triangle,0.01f,0.01f}, // 35: PTERANODON2, VA 0x004F89C8
    {432,7,4,8,0,50,4,6,FossilSetup::Pipe,0.01f,0.03f}, // 36: PTERANODON3, VA 0x004F8958
    {416,6,7,7,0,35,6,6,FossilSetup::Pipe,0.005f,0.02f}, // 37: STEGOSAURUS1, VA 0x004F88E0
    {432,5,2,10,0,45,3,6,FossilSetup::InvertedTriangle,0.02f,0.03f}, // 38: STEGOSAURUS2, VA 0x004F8868
    {448,6,5,7,0,40,6,5,FossilSetup::InvertedTriangle,0.01f,0.01f}, // 39: STEGOSAURUS3, VA 0x004F87F0
    {416,5,4,10,0,11,4,6,FossilSetup::Pipe,0.01f,0.03f}, // 40: TRICERATOPS1, VA 0x004F8778
    {448,6,3,9,0,40,3,6,FossilSetup::Triangle,0.01f,0.02f}, // 41: TRICERATOPS2, VA 0x004F8700
    {448,6,4,8,0,50,4,5,FossilSetup::Pipe,0.01f,0.01f}, // 42: TRICERATOPS3, VA 0x004F8688
    {416,7,7,7,0,80,3,6,FossilSetup::Pipe,0.015f,0.02f}, // 43: TYRANNOSAURUS1, VA 0x004F8610
    {368,6,1,10,0,90,3,7,FossilSetup::Triangle,0.015f,0.03f}, // 44: TYRANNOSAURUS2, VA 0x004F8590
    {432,9,6,9,0,150,5,7,FossilSetup::Pipe,0.0050f,0.0025f}, // 45: TYRANNOSAURUS3, VA 0x004F8518
};
inline constexpr int imageOffsets[15][3][2] = {
    {{104,112},{36,108},{71,42}},
    {{54,105},{153,105},{103,139}},
    {{82,205},{132,238},{115,139}},
    {{60,306},{192,174},{44,207}},
    {{155,227},{122,161},{89,161}},
    {{133,240},{83,207},{116,141}},
    {{99,302},{33,236},{33,170}},
    {{137,276},{253,177},{121,177}},
    {{89,270},{40,170},{304,236}},
    {{49,298},{214,298},{181,166}},
    {{142,285},{291,252},{192,186}},
    {{209,295},{94,196},{259,196}},
    {{148,338},{49,139},{329,238}},
    {{248,332},{248,200},{99,167}},
    {{47,201},{245,332},{410,201}},
};
inline constexpr const char* resources[15] = {
    "images/fossils/trilobyte",
    "images/fossils/brachiopod",
    "images/fossils/ammonite",
    "images/fossils/crinoid",
    "images/fossils/coelacanth",
    "images/fossils/dimetrodon",
    "images/fossils/plateosaurus",
    "images/fossils/archaeopteryx",
    "images/fossils/parasaurolophus",
    "images/fossils/brontosaurus",
    "images/fossils/ankylosaurus",
    "images/fossils/pteranodon",
    "images/fossils/stegosaurus",
    "images/fossils/triceratops",
    "images/fossils/tyrannosaurus",
};
}
