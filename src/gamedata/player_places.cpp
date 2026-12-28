// player_places.cpp - finding the game's check whether the player walks, and the places it reads.
#include "gamedata/player_places.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string_view>
#include <vector>
#include "gamedata/code_search.h"

namespace dtvr::gamedata {
namespace {

// cmp dword ptr [rcx + controls], 2; je second  (build 27366926: 83 B9 F0 54 01 00 02 74 0B)
constexpr std::array<unsigned, 9> kFirst{0x83, 0xB9, kAny, kAny, kAny, kAny, 0x02, 0x74, kAny};
constexpr std::size_t kControlsAt = 2;
constexpr std::size_t kJumpAt = 8;  // the jump's distance, from the end of kFirst

// second, up to build 27366926: mov eax, [rcx + index]; test eax, eax; js out; mov r8, [rcx + machines];
// mov rdx, [rcx + machines + 8], the list's begin and end.
constexpr std::array<unsigned, 24> kSecond{0x8B, 0x81, kAny, kAny, kAny, kAny, 0x85, 0xC0, 0x78, kAny, 0x4C, 0x8B,
                                           0x81, kAny, kAny, kAny, kAny, 0x48, 0x8B, 0x91, kAny, kAny, kAny, kAny};
constexpr std::size_t kIndexAt = 2;
constexpr std::size_t kFirstMachineAt = 13;
constexpr std::size_t kEndMachineAt = 20;
// second, from build 27535554 (2026-12-20): mov eax, [rcx + index]; test eax, eax; js out; cmp rax, [rcx + machines +
// 8]; jae out; mov rdx, [rcx + machines], the list's pointer and count.
constexpr std::array<unsigned, 24> kCountedSecond{0x8B, 0x81, kAny, kAny, kAny, kAny, 0x85, 0xC0,
                                                  0x78, kAny, 0x48, 0x3B, 0x81, kAny, kAny, kAny,
                                                  kAny, 0x73, kAny, 0x48, 0x8B, 0x91, kAny, kAny};
constexpr std::size_t kCountAt = 13;
constexpr std::size_t kCountedMachinesAt = 22;
constexpr std::size_t kPointerBytes = 8;

constexpr std::size_t kLongestName = 63;

// mov rdx, [r + count]; mov rax, [r + list]; lea rdx, [rdx + rdx * 8]; shl rdx, 5 (build 27535554, 0x116907b, with
// the world in r15; build 27700264, 0x105664c, in r14), from after the first REX byte.
constexpr std::array<unsigned, 21> kDrawListSize{0x8B,
                                                 open(0x90, kLast),
                                                 kAny,
                                                 kAny,
                                                 kAny,
                                                 kAny,
                                                 open(0x48, kRexLast),
                                                 0x8B,
                                                 open(0x80, kLast),
                                                 kAny,
                                                 kAny,
                                                 kAny,
                                                 kAny,
                                                 0x48,
                                                 0x8D,
                                                 0x14,
                                                 0xD2,
                                                 0x48,
                                                 0xC1,
                                                 0xE2,
                                                 0x05};
constexpr std::size_t kDrawCountAt = 2;
constexpr std::size_t kDrawListAt = 9;

// movzx eax, byte [rcx + begun]; mov r12, rcx; mov [rsp + ..], al; test al, al; jne (build 27535554, 0x11ae464).
constexpr std::array<unsigned, 20> kStepBegunRead{0x0F, 0xB6, 0x81, kAny, kAny, kAny, kAny, 0x49, 0x89, 0xCC,
                                                  0x88, 0x84, 0x24, kAny, kAny, kAny, kAny, 0x84, 0xC0, 0x75};
constexpr std::size_t kStepBegunAt = 3;

// The farthest the beginning of a long function is before the code that tells which it is: the pushes and the saving of
// ten xmm registers take 0x75 bytes (build 27535554).
constexpr std::size_t kMostPrologue = 0x100;

// mov byte [r + begun], 1: the first part marks the step as begun, in one place (build 27535554, 0x11b9cf9; build
// 27700264, 0x10a4e29), from after the REX byte.
constexpr std::array<unsigned, 7> kStepMarked{0xC6, open(0x80, kLast), kAny, kAny, kAny, kAny, 0x01};
constexpr std::size_t kStepMarkedAt = 2;

// mov rax, [rip + ..]; mov rcx, the world; vmovss [rax], xmm0; call .. (build 27535554, 0x973f2a; build 27700264,
// 0x922ef8).
constexpr std::array<unsigned, 19> kStepBetweenCalled{
    0x48, 0x8B, 0x05, kAny, kAny, kAny, kAny, open(0x48, kRexMiddle), 0x89, open(0xC1, kMiddle), 0xC5, 0xFA,
    0x11, 0x00, 0xE8, kAny, kAny, kAny, kAny};
constexpr std::size_t kStepBetweenCallAt = 15;

// Where the game adds a figure to its table, in three pieces with a register reloaded between them or not (build
// 27535554, 0xeab937; build 27700264, 0xd8f4af): mov rax, [r + count]; cmp rax, [r + room]; je ..
constexpr std::array<unsigned, 19> kFigureRoom{0x8B,
                                               open(0x80, kLast),
                                               kAny,
                                               kAny,
                                               kAny,
                                               kAny,
                                               open(0x48, kRexLast),
                                               0x3B,
                                               open(0x80, kLast),
                                               kAny,
                                               kAny,
                                               kAny,
                                               kAny,
                                               0x0F,
                                               0x84,
                                               kAny,
                                               kAny,
                                               kAny,
                                               kAny};
constexpr std::size_t kFigureCountAt = 2;
constexpr std::size_t kFigureRoomAt = 9;
// mov rdx, rax; shl rdx, 5; add rdx, [r + table]; mov [rdx], the walker
constexpr std::array<unsigned, 17> kFigureRecord{0x48,
                                                 0x89,
                                                 0xC2,
                                                 0x48,
                                                 0xC1,
                                                 0xE2,
                                                 0x05,
                                                 open(0x48, kRexLast),
                                                 0x03,
                                                 open(0x90, kLast),
                                                 kAny,
                                                 kAny,
                                                 kAny,
                                                 kAny,
                                                 open(0x48, kRexMiddle),
                                                 0x89,
                                                 open(0x02, kMiddle)};
constexpr std::size_t kFigureTableAt = 10;
// mov [rdx + 8], the entry; mov [rdx + 0x10], ..; mov [rdx + 0x18], ..
constexpr std::array<unsigned, 12> kFigureFilled{open(0x48, kRexMiddle), 0x89, open(0x42, kMiddle), 0x08,
                                                 open(0x48, kRexMiddle), 0x89, open(0x42, kMiddle), 0x10,
                                                 open(0x48, kRexMiddle), 0x89, open(0x42, kMiddle), 0x18};
constexpr std::size_t kReloadBytes = 8;  // mov r, [rsp + ..], the most between two pieces

// Where the game notes a rider's entry (build 27535554, 0xeac510; build 27700264, 0xd8ff09), in two pieces: cmp r, r;
// mov rdx, [r + draw count]; mov rax, [r + table]
constexpr std::array<unsigned, 16> kRiderNoted{0x39,
                                               open(0xC0, kBoth),
                                               open(0x48, kRexLast),
                                               0x8B,
                                               open(0x90, kLast),
                                               kAny,
                                               kAny,
                                               kAny,
                                               kAny,
                                               open(0x48, kRexLast),
                                               0x8B,
                                               open(0x80, kLast),
                                               kAny,
                                               kAny,
                                               kAny,
                                               kAny};
constexpr std::size_t kRiderDrawCountAt = 5;
constexpr std::size_t kRiderTableAt = 12;
// mov [rax + r + 0x10], rdx; cmp rdx, [r + draw room]
constexpr std::array<unsigned, 12> kRiderEntry{open(0x48, kRexIndex),
                                               0x89,
                                               0x54,
                                               open(0x00, kMiddle),
                                               0x10,
                                               open(0x48, kRexLast),
                                               0x3B,
                                               open(0x90, kLast),
                                               kAny,
                                               kAny,
                                               kAny,
                                               kAny};
constexpr std::size_t kRiderDrawRoomAt = 8;

// Where the game goes through that table before it draws (build 27535554, 0xe867f1; build 27700264, 0xd7a1a0): cmp r,
// [r + count]; jae ..; mov rdx, r; mov rcx, the world; mov r, [r + table]; call ..
constexpr std::array<unsigned, 26> kRidesPassed{0x3B,
                                                open(0x80, kBoth),
                                                kAny,
                                                kAny,
                                                kAny,
                                                kAny,
                                                0x0F,
                                                0x83,
                                                kAny,
                                                kAny,
                                                kAny,
                                                kAny,
                                                open(0x48, kRexMiddle),
                                                0x89,
                                                open(0xC2, kMiddle),
                                                open(0x48, kRexMiddle),
                                                0x89,
                                                open(0xC1, kMiddle),
                                                open(0x48, kRexBoth),
                                                0x8B,
                                                open(0x80, kBoth),
                                                kAny,
                                                kAny,
                                                kAny,
                                                kAny,
                                                0xE8};
constexpr std::size_t kRidesCountAt = 2;
constexpr std::size_t kRidesTableAt = 21;

// movsxd r, dword [b + player]; add r, [b + walkers]; cmp with r (build 27535554, 0xe89667 and many more), from after
// the first REX byte. The two operands have the same registers.
constexpr std::array<unsigned, 15> kPlayerWalker{0x63,
                                                 open(0x80, kBoth),
                                                 kAny,
                                                 kAny,
                                                 kAny,
                                                 kAny,
                                                 open(0x48, kRexBoth),
                                                 0x03,
                                                 open(0x80, kBoth),
                                                 kAny,
                                                 kAny,
                                                 kAny,
                                                 kAny,
                                                 open(0x48, kRexBoth),
                                                 open(0x39, 0x02)};
constexpr std::size_t kPlayerOperandAt = 1;
constexpr std::size_t kPlayerWalkerAt = 2;
constexpr std::size_t kWalkersOperandAt = 8;

// The beginning of the function that sets the aim ray (build 27535554, 0xd26380): push rsi; push rbx; sub rsp, ..;
// vmovq xmm4, [r8]; vpinsrq xmm1, xmm4, [r8 + 8], 1; vmulps xmm0, xmm1, xmm1; lea rsi, [rsp + ..]; mov rbx, rcx;
// and rsi, -32; vmovshdup xmm3, xmm0; vmovhlps xmm2, xmm0, xmm0; vaddps xmm0, xmm0, xmm3; vmovss xmm3, [rip + ..];
// vaddps xmm0, xmm0, xmm2; vmovdqu ymm2, [rdx]; vmovdqu [rcx + origin], ymm2; vcomiss xmm3, xmm0; setb al;
// mov [rcx + flag], al.
constexpr std::array<unsigned, 86> kAimSetter{
    0x56, 0x53, 0x48, 0x81, 0xEC, kAny, kAny, kAny, kAny, 0xC4, 0xC1, 0x7A, 0x7E, 0x20, 0xC4, 0xC3, 0xD9, 0x22,
    0x48, 0x08, 0x01, 0xC5, 0xF0, 0x59, 0xC1, 0x48, 0x8D, 0x74, 0x24, kAny, 0x48, 0x89, 0xCB, 0x48, 0x83, 0xE6,
    0xE0, 0xC5, 0xFA, 0x16, 0xD8, 0xC5, 0xF8, 0x12, 0xD0, 0xC5, 0xF8, 0x58, 0xC3, 0xC5, 0xFA, 0x10, 0x1D, kAny,
    kAny, kAny, kAny, 0xC5, 0xF8, 0x58, 0xC2, 0xC5, 0xFE, 0x6F, 0x12, 0xC5, 0xFE, 0x7F, 0x91, kAny, kAny, kAny,
    kAny, 0xC5, 0xF8, 0x2F, 0xD8, 0x0F, 0x92, 0xC0, 0x88, 0x81, kAny, kAny, kAny, kAny};
constexpr std::size_t kAimOriginAt = 69;
constexpr std::size_t kAimFlagAt = 82;
// The flag is this little before the origin at most: 8 bytes in build 27535554, 0x20 in build 27700264.
constexpr std::size_t kMostFlagBeforeOrigin = 0x20;

// Further in that function, where it works out what the ray meets (build 27535554, 0xd263fc; build 27700264, 0xc44f3c):
// mov rdx, rbx (the world); mov rcx, rsi (the record to fill); vzeroupper; call work; vmovdqu ymm0, [rsi]; mov rcx,
// rbx; and soon, when it has loaded other arguments: vmovdqu [rbx + record], ymm0.
constexpr std::array<unsigned, 21> kAimWorked{0x48, 0x89, 0xDA, 0x48, 0x89, 0xF1, 0xC5, 0xF8, 0x77, 0xE8, kAny,
                                              kAny, kAny, kAny, 0xC5, 0xFE, 0x6F, 0x06, 0x48, 0x89, 0xD9};
constexpr std::array<unsigned, 4> kAimKept{0xC5, 0xFE, 0x7F, 0x83};
constexpr std::size_t kAimWorkCallAt = 10;      // the call's distance, from the 4 bytes' end
constexpr std::size_t kAimKeptWithin = 0x30;    // bytes after the call's piece (0x18 in build 27700264)
constexpr std::size_t kAimSetterLength = 0xC0;  // bytes of the setter that hold both (0x95 in build 27535554)

// The function called there (build 27535554, 0xd258d0): push r15; push r14; push rdi; push rsi; push rbx; sub rsp, ..
constexpr std::array<unsigned, 10> kAimWorkBegins{0x41, 0x57, 0x41, 0x56, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC};
// In it: cmp dword [rsi + tool], 8 (the spray can).
constexpr std::array<unsigned, 7> kAimSpray{0x83, 0xBE, kAny, kAny, kAny, kAny, 0x08};
constexpr std::size_t kAimSprayToolAt = 2;
// And where it is the spray can's: vmovss xmm6, [rsi + reach]; mov eax, -1; lea r8, [rsp + ..].
constexpr std::array<unsigned, 17> kAimSprayReach{0xC5, 0xFA, 0x10, 0xB6, kAny, kAny, kAny, kAny, 0xB8,
                                                  0xFF, 0xFF, 0xFF, 0xFF, 0x4C, 0x8D, 0x84, 0x24};
constexpr std::size_t kAimSprayReachAt = 4;
constexpr std::size_t kAimWorkLength = 0x600;  // bytes of the function that hold both (0x4ef in build 27535554)

// Where the chain's code compares a distance with its reach (build 27535554, 0x124a268 and three more): vsqrtsd xmm0,
// xmm0, xmm0; vcvtsd2ss xmm0, xmm0, xmm0; vcomiss xmm0, [r + reach].
constexpr std::array<unsigned, 16> kChainReached{
    0xC5, 0xFB, 0x51, 0xC0, 0xC5, 0xFB, 0x5A, 0xC0, 0xC5, 0xF8, 0x2F, open(0x80, kLast), kAny, kAny, kAny, kAny};
constexpr std::size_t kChainReachAt = 12;
// Where it takes the angle around the ray its targets are looked for in, `chain.look_deg`, times a number: vmulss xmm0,
// xmm0, [r + angle].
constexpr std::array<unsigned, 8> kChainAngle{0xC5, 0xFA, 0x59, open(0x80, kLast), kAny, kAny, kAny, kAny};
constexpr std::size_t kChainAngleAt = 4;
constexpr std::size_t kChainAngleAfterReach = 0x1C;  // in the settings' block, as the game reads them one by one

// Where the play screen reads the two walk controls and takes its camera's yaw for them (build 27535554, 0x97ac25;
// build 27700264, 0x92abdb), in pieces with the other two arguments set between them: mov edx, ahead; mov rcx, ..; call
// reader
constexpr std::array<unsigned, 13> kWalkAhead{0xBA, kAny, 0x00, 0x00, 0x00, 0x48, 0x89, open(0xC1, kMiddle),
                                              0xE8, kAny, kAny, kAny, kAny};
constexpr std::size_t kWalkControlAt = 1;
constexpr std::size_t kWalkAheadCallAt = 9;  // the call's distance, from the 4 bytes' end
// mov edx, right
constexpr std::array<unsigned, 5> kWalkRight{0xBA, kAny, 0x00, 0x00, 0x00};
constexpr std::size_t kWalkArgumentsBytes = 12;  // the most between, four moves of registers
// vmovups xmm8, xmm0 (the first result kept); call reader
constexpr std::array<unsigned, 9> kWalkRightCall{0xC5, 0x78, 0x10, 0xC0, 0xE8, kAny, kAny, kAny, kAny};
constexpr std::size_t kWalkRightCallAt = 5;
// vmovups xmm6, xmm0 (the second)
constexpr std::array<unsigned, 4> kWalkRightKept{0xC5, 0xF8, 0x10, 0xF0};
// vmovss xmm0, [r + yaw], from after the instruction's first bytes; both within so many bytes after the second call
constexpr std::array<unsigned, 6> kWalkYaw{0x10, open(0x80, kLast), kAny, kAny, kAny, kAny};
constexpr std::size_t kWalkYawWithin = 40;

// Where the renderer asks for the drill's spot (build 27535554, 0xcbce70; build 27700264, 0xc015f0): lea rdx, [rsi +
// 0x80]; lea r8, [rsp + ..]; mov rcx, rbp; call spot; test al, al; je ..; vmovupd ymm1, [rsi + 0x80]; vsubpd ymm1,
// ymm1, [r14] (from the camera).
constexpr std::array<unsigned, 44> kSpotAsked{0x48, 0x8D, 0x96, 0x80, 0x00, 0x00, 0x00, 0x4C, 0x8D, 0x84, 0x24,
                                              kAny, kAny, kAny, kAny, 0x48, 0x89, 0xE9, 0xE8, kAny, kAny, kAny,
                                              kAny, 0x84, 0xC0, 0x0F, 0x84, kAny, kAny, kAny, kAny, 0xC5, 0xFD,
                                              0x10, 0x8E, 0x80, 0x00, 0x00, 0x00, 0xC4, 0xC1, 0x75, 0x5C, 0x0E};
constexpr std::size_t kSpotCallAt = 19;  // the call's distance, from the 4 bytes' end
// And works out its radius right after: vmulss xmm0, xmm0, [rbp + size]; vinsertps xmm1, xmm1, xmm0, 0x30. Before it,
// in an order of the compiler's own, the distance the radius grows from is read, [rbp + far].
constexpr std::array<unsigned, 14> kSpotRadius{0xC5, 0xFA, 0x59, 0x85, kAny, kAny, kAny,
                                               kAny, 0xC4, 0xE3, 0x71, 0x21, 0xC8, 0x30};
constexpr std::size_t kSpotSizeAt = 4;
constexpr std::size_t kSpotRadiusWithin = 0x60;  // bytes after the piece above (0x4e in build 27535554)
constexpr std::array<unsigned, 5> kSpotFar{open(0x85, kMiddle), kAny, kAny, kAny, kAny};
constexpr std::size_t kSpotFarAt = 1;

// The function's beginning (build 27535554, 0xdc1ce0; build 27700264, 0xdb7190): push rbp; push rdi; push rsi; push
// rbx; sub rsp, ..
constexpr std::array<unsigned, 7> kSpotBegins{0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC};
// In it: cmp dword [rbx + tool], 4 (the drill); jne.
constexpr std::array<unsigned, 9> kSpotDrill{0x83, 0xBB, kAny, kAny, kAny, kAny, 0x04, 0x0F, 0x85};
constexpr std::size_t kSpotToolAt = 2;
// And, where the drill has no place: vmovdqu ymm0, [rbx + point]; movzx r, byte [rbx + aimed], with a REX byte or
// without; vmovdqu [the point given], ymm0.
constexpr std::array<unsigned, 8> kSpotPoint{0xC5, 0xFE, 0x6F, 0x83, kAny, kAny, kAny, kAny};
constexpr std::array<unsigned, 10> kSpotAimed{0x0F, 0xB6, open(0x83, kMiddle), kAny, kAny, kAny, kAny, 0xC5,
                                              0xFE, 0x7F};
constexpr std::size_t kSpotPointAt = 4;
constexpr std::size_t kSpotAimedAt = 3;
constexpr std::size_t kSpotLength = 0x180;  // bytes of the function that hold all (0x116 in build 27535554, 0x164 in
                                            // build 27700264)
constexpr std::size_t kAimPointAfterAimed = 0x20;  // in the aim's record: the byte first, the point 0x20 after
constexpr std::size_t kFloatBytes = 4;

// The beginning of the function that works out a shadow map's matrix (build 27535554, 0xc63de0): sub rsp, 0x108; xmm6
// to xmm13 kept; vmovss xmm6, [rsp + 0x130] (the fifth argument, the map's width); vmovq xmm9, [rdx] (the light's way,
// the second); vmulss xmm6, xmm6, [rip + 0.5].
constexpr std::array<unsigned, 100> kShadowMatrix{
    0x48, 0x81, 0xEC, 0x08, 0x01, 0x00, 0x00, 0xC5, 0xF8, 0x11, 0xB4, 0x24, 0x80, 0x00, 0x00, 0x00, 0xC5,
    0xF8, 0x11, 0xBC, 0x24, 0x90, 0x00, 0x00, 0x00, 0xC5, 0x78, 0x11, 0x84, 0x24, 0xA0, 0x00, 0x00, 0x00,
    0xC5, 0x78, 0x11, 0x8C, 0x24, 0xB0, 0x00, 0x00, 0x00, 0xC5, 0x78, 0x11, 0x94, 0x24, 0xC0, 0x00, 0x00,
    0x00, 0xC5, 0x78, 0x11, 0x9C, 0x24, 0xD0, 0x00, 0x00, 0x00, 0xC5, 0x78, 0x11, 0xA4, 0x24, 0xE0, 0x00,
    0x00, 0x00, 0xC5, 0x78, 0x11, 0xAC, 0x24, 0xF0, 0x00, 0x00, 0x00, 0xC5, 0xFA, 0x10, 0xB4, 0x24, 0x30,
    0x01, 0x00, 0x00, 0xC5, 0x7A, 0x7E, 0x0A, 0xC5, 0xCA, 0x59, 0x35, kAny, kAny, kAny, kAny};

// The beginning of the function that works out a mirror's camera (build 27535554, 0x128510): sub rsp, 0x168; xmm6 to
// xmm15 kept; vmovss xmm1, [rip + 0.25] (the least wide); vmovups xmm8, [rdx] (the glass's middle, the second
// argument); vmovss [rsp + 0x180], xmm2 (how far it draws); mov rax, rcx (what it writes); vmovss xmm2, [rsp + 0x190]
// (the fifth argument, how wide the mirror shows).
constexpr std::array<unsigned, 130> kMirrorCamera{
    0x48, 0x81, 0xEC, 0x68, 0x01, 0x00, 0x00, 0xC5, 0xF8, 0x11, 0xB4, 0x24, 0xC0, 0x00, 0x00, 0x00, 0xC5, 0xF8, 0x11,
    0xBC, 0x24, 0xD0, 0x00, 0x00, 0x00, 0xC5, 0x78, 0x11, 0x84, 0x24, 0xE0, 0x00, 0x00, 0x00, 0xC5, 0x78, 0x11, 0x8C,
    0x24, 0xF0, 0x00, 0x00, 0x00, 0xC5, 0x78, 0x11, 0x94, 0x24, 0x00, 0x01, 0x00, 0x00, 0xC5, 0x78, 0x11, 0x9C, 0x24,
    0x10, 0x01, 0x00, 0x00, 0xC5, 0x78, 0x11, 0xA4, 0x24, 0x20, 0x01, 0x00, 0x00, 0xC5, 0x78, 0x11, 0xAC, 0x24, 0x30,
    0x01, 0x00, 0x00, 0xC5, 0x78, 0x11, 0xB4, 0x24, 0x40, 0x01, 0x00, 0x00, 0xC5, 0x78, 0x11, 0xBC, 0x24, 0x50, 0x01,
    0x00, 0x00, 0xC5, 0xFA, 0x10, 0x0D, kAny, kAny, kAny, kAny, 0xC5, 0x78, 0x10, 0x02, 0xC5, 0xFA, 0x11, 0x94, 0x24,
    0x80, 0x01, 0x00, 0x00, 0x48, 0x89, 0xC8, 0xC5, 0xFA, 0x10, 0x94, 0x24, 0x90, 0x01, 0x00, 0x00};

// How the function that draws the mirrors begins (build 27535554, 0xca4460): eight registers kept; sub rsp, 0x9c8; xmm6
// to xmm12 kept; its arguments read; cmp qword [rcx + 0xaf0], 0 (how many mirrors); a jump; the least side of a
// mirror's picture; vmovss xmm2, [rcx + 0x65c] (the side set); mov rdx, [rcx + 0xb58] (the image with them all).
constexpr std::array<unsigned, 144> kMirrorDraw{
    0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC, 0xC8, 0x09, 0x00,
    0x00, 0xC5, 0xF8, 0x11, 0xB4, 0x24, 0x50, 0x09, 0x00, 0x00, 0xC5, 0xF8, 0x11, 0xBC, 0x24, 0x60, 0x09, 0x00,
    0x00, 0xC5, 0x78, 0x11, 0x84, 0x24, 0x70, 0x09, 0x00, 0x00, 0xC5, 0x78, 0x11, 0x8C, 0x24, 0x80, 0x09, 0x00,
    0x00, 0xC5, 0x78, 0x11, 0x94, 0x24, 0x90, 0x09, 0x00, 0x00, 0xC5, 0x78, 0x11, 0x9C, 0x24, 0xA0, 0x09, 0x00,
    0x00, 0xC5, 0x78, 0x11, 0xA4, 0x24, 0xB0, 0x09, 0x00, 0x00, 0x4C, 0x8B, 0xBC, 0x24, 0x30, 0x0A, 0x00, 0x00,
    0x4C, 0x89, 0x8C, 0x24, 0x28, 0x0A, 0x00, 0x00, 0x48, 0x89, 0xCB, 0x48, 0x89, 0xD6, 0x4C, 0x89, 0xC5, 0x48,
    0x83, 0xB9, 0xF0, 0x0A, 0x00, 0x00, 0x00, 0x0F, 0x84, kAny, kAny, kAny, kAny, 0xC5, 0xFA, 0x10, 0x05, kAny,
    kAny, kAny, kAny, 0xC5, 0xFA, 0x10, 0x91, 0x5C, 0x06, 0x00, 0x00, 0x48, 0x8B, 0x91, 0x58, 0x0B, 0x00, 0x00};
// Its loop over them (0x3a0 bytes on in build 27535554, 0x3d0 in build 27700264): imul r10, the mirror, 0x170 (an
// entry's bytes); mov rdx, [rsp + 0xa28]; mov r8d, 0x850 (a view block's bytes); mov rcx, ..; add r10, [rbx + 0xae8]
// (the first entry).
constexpr std::size_t kMirrorLoopWithin = 0x600;
constexpr std::array<unsigned, 31> kMirrorLoop{0x4D, 0x69, open(0xD0, kLast),
                                               0x70, 0x01, 0x00,
                                               0x00, 0x48, 0x8B,
                                               0x94, 0x24, 0x28,
                                               0x0A, 0x00, 0x00,
                                               0x41, 0xB8, 0x50,
                                               0x08, 0x00, 0x00,
                                               0x4C, 0x89, open(0xC1, kMiddle),
                                               0x4C, 0x03, 0x93,
                                               0xE8, 0x0A, 0x00,
                                               0x00};

// Where the renderer has the machines' parts selected for each mirror (build 27535554, 0xcb5862; build 27700264,
// 0xbf9742): call select; add r, 0x170 (the next entry); mov [r - 0x50], eax (how many parts, in this one).
constexpr std::array<unsigned, 15> kPartsSelected{
    0xE8, kAny, kAny, kAny, kAny, 0x48, 0x81, open(0xC0, kLast), 0x70, 0x01, 0x00, 0x00, 0x89, open(0x40, kLast), 0xB0};
constexpr std::size_t kPartsSelectedCallAt = 1;
// The arguments it is given, in this order, in the bytes before the call: lea rax, [r + 0x144] (the counts); mov dword
// [rsp + 0x48], 0 (the tenth argument, the last); lea rax, [r + 0x124] (the firsts); lea rdx, [r + 0xd0] (the
// mirror's view-projection); mov r9d, 1 (the kind).
constexpr std::size_t kPartsArgumentsWithin = 0x70;  // (0x5d in both builds)
constexpr std::array<unsigned, 7> kPartsCounts{0x48, 0x8D, open(0x80, kLast), 0x44, 0x01, 0x00, 0x00};
constexpr std::array<unsigned, 8> kPartsShadows{0xC7, 0x44, 0x24, 0x48, 0x00, 0x00, 0x00, 0x00};
constexpr std::array<unsigned, 7> kPartsFirsts{0x48, 0x8D, open(0x80, kLast), 0x24, 0x01, 0x00, 0x00};
constexpr std::array<unsigned, 7> kPartsView{0x48, 0x8D, open(0x90, kLast), 0xD0, 0x00, 0x00, 0x00};
constexpr std::array<unsigned, 6> kPartsKind{0x41, 0xB9, 0x01, 0x00, 0x00, 0x00};

// Where the play screen names what the player is in, for the F8 dump (build 27535554, 0x97e9f9): lea rdx, [rip +
// "play"]; cmp byte [rsp + wheel], 0; lea rax, [rip + "wheel"]; cmovne rdx, rax.
constexpr std::array<unsigned, 26> kWheelNamed{0x48, 0x8D, 0x15, kAny, kAny, kAny, kAny, 0x80, 0xBC,
                                               0x24, kAny, kAny, kAny, kAny, 0x00, 0x48, 0x8D, 0x05,
                                               kAny, kAny, kAny, kAny, 0x48, 0x0F, 0x45, 0xD0};
constexpr std::size_t kWheelPlayAt = 3;  // the text's distance, from the 4 bytes' end
constexpr std::size_t kWheelAt = 10;
constexpr std::size_t kWheelTextAt = 18;  // the same
constexpr std::string_view kPlayText = "play";
constexpr std::string_view kWheelText = "wheel";

// The places, when the check begins at this byte of a section.
std::optional<PlayerPlaces> placesAt(std::span<const std::byte> code, std::size_t place) {
    if (!matches(code, place, kFirst)) {
        return std::nullopt;
    }
    const std::size_t second = place + kFirst.size() + std::to_integer<std::size_t>(code[place + kJumpAt]);
    const std::size_t controls = number(code, place + kControlsAt);
    if (matches(code, second, kCountedSecond) && second + kCountedMachinesAt + sizeof(std::uint32_t) <= code.size()) {
        const std::uint32_t machines = number(code, second + kCountedMachinesAt);
        if (number(code, second + kCountAt) != machines + kPointerBytes) {
            return std::nullopt;
        }
        return PlayerPlaces{
            .controls = controls, .index = number(code, second + kIndexAt), .machines = machines, .counted = true};
    }
    if (!matches(code, second, kSecond)) {
        return std::nullopt;
    }
    const std::uint32_t machines = number(code, second + kFirstMachineAt);
    if (number(code, second + kEndMachineAt) != machines + kPointerBytes) {
        return std::nullopt;
    }
    return PlayerPlaces{
        .controls = controls, .index = number(code, second + kIndexAt), .machines = machines, .counted = false};
}

// mov r1, [r + view]; sub r1, 1; js (build 27366926: 8B 96 00 55 01 00 83 EA 01 0F 88). In build 27700264, 0xf79ec6, r1
// is copied to r2 and kept on the stack before the one is taken off r2.
constexpr unsigned kLoad = 0x8B;
constexpr unsigned kStore = 0x89;
constexpr unsigned kModMask = 0xC0;
constexpr unsigned kBaseAndPlace = 0x80;  // ModRM mod 10: a base register and a 32-bit place
constexpr unsigned kRegisters = 0xC0;     // ModRM mod 11: two registers
constexpr unsigned kRegisterMask = 7;
constexpr unsigned kRegisterShift = 3;
constexpr unsigned kIndexByte = 4;             // r/m 100: an index byte follows, another shape
constexpr unsigned kSubtractImmediate = 0xE8;  // 83 /5 on a register: sub r32, imm8
constexpr std::array<unsigned, 7> kKeptOnStack{kStore, open(0x84, kMiddle), 0x24, kAny, kAny, kAny, kAny};
constexpr std::size_t kViewPlaceAt = 2;
constexpr std::size_t kViewLoadBytes = 6;
constexpr std::size_t kViewLongest = 24;  // bytes, more than all of it

// The view's place, when the load of it begins at this byte.
std::optional<std::size_t> viewAt(std::span<const std::byte> bytes, std::size_t place, std::size_t controls) {
    const auto byte = [&](std::size_t where) {
        return std::to_integer<unsigned>(bytes[where]);
    };
    const unsigned modrm = byte(place + 1);
    if ((modrm & kModMask) != kBaseAndPlace || (modrm & kRegisterMask) == kIndexByte) {
        return std::nullopt;
    }
    const unsigned loaded = (modrm >> kRegisterShift) & kRegisterMask;
    const auto isOfLoaded = [&](std::size_t where) {
        return ((byte(where) >> kRegisterShift) & kRegisterMask) == loaded;
    };
    unsigned lessened = loaded;
    std::size_t next = place + kViewLoadBytes;
    if (byte(next) == kStore && (byte(next + 1) & kModMask) == kRegisters && isOfLoaded(next + 1)) {
        lessened = byte(next + 1) & kRegisterMask;
        next += 2;
    }
    if (matches(bytes, next, kKeptOnStack) && isOfLoaded(next + 1)) {
        next += kKeptOnStack.size();
    }
    const std::array<unsigned, 5> takeOneJump{0x83, kSubtractImmediate | lessened, 0x01, 0x0F, 0x88};
    if (!matches(bytes, next, takeOneJump)) {
        return std::nullopt;
    }
    const std::size_t view = number(bytes, place + kViewPlaceAt);
    return view > controls && view <= controls + kMostViewAfterControls ? std::optional(view) : std::nullopt;
}

// The place of a ModRM operand with a base register and a 32-bit place, [r + place] or [r + i * s + place]: where its
// four bytes start, and the register of the ModRM's middle field. modrm: the ModRM byte's position.
struct Operand {
    std::size_t placeAt = 0;
    unsigned middle = 0;
};

std::optional<Operand> operandAt(std::span<const std::byte> code, std::size_t modrm) {
    const auto value = std::to_integer<unsigned>(code[modrm]);
    if ((value & kModMask) != kBaseAndPlace) {
        return std::nullopt;
    }
    const std::size_t indexByte = (value & kRegisterMask) == kIndexByte ? 1 : 0;
    return Operand{.placeAt = modrm + 1 + indexByte, .middle = (value >> kRegisterShift) & kRegisterMask};
}

bool isRex(std::byte value) {
    constexpr unsigned kFirstRexByte = 0x40;
    constexpr unsigned kLastRexByte = 0x4F;
    const auto number = std::to_integer<unsigned>(value);
    return number >= kFirstRexByte && number <= kLastRexByte;
}

std::size_t afterRex(std::span<const std::byte> code, std::size_t place) {
    return isRex(code[place]) ? place + 1 : place;
}

constexpr unsigned kCompareByte = 0x80;  // cmp with a byte

// The record, when its copy's code begins at this byte of a section, with or without a REX byte:
// cmp byte [r + unless], 0; jne rel32; mov r32, [r + index]; add that r32, 1.
constexpr std::size_t kLongestCopy = 40;  // bytes, more than the longest form

std::optional<std::size_t> recordAt(std::span<const std::byte> code, std::size_t place) {
    constexpr unsigned kCompare = 7;  // 80 /7
    constexpr std::array<unsigned, 3> kZeroJumpIfNot{0x00, 0x0F, 0x85};
    constexpr std::size_t kJumpBytes = 4;
    constexpr unsigned kArithmetic = 0x83;    // with a byte
    constexpr unsigned kAddImmediate = 0xC0;  // 83 /0 on a register
    constexpr std::array<unsigned, 1> kOne{0x01};
    if (place + kLongestCopy > code.size()) {
        return std::nullopt;
    }
    std::size_t next = afterRex(code, place);
    const std::optional<Operand> compared =
        std::to_integer<unsigned>(code[next]) == kCompareByte ? operandAt(code, next + 1) : std::nullopt;
    if (!compared || compared->middle != kCompare || !matches(code, compared->placeAt + 4, kZeroJumpIfNot)) {
        return std::nullopt;
    }
    next = afterRex(code, compared->placeAt + 4 + kZeroJumpIfNot.size() + kJumpBytes);
    const std::optional<Operand> loaded =
        std::to_integer<unsigned>(code[next]) == kLoad ? operandAt(code, next + 1) : std::nullopt;
    if (!loaded) {
        return std::nullopt;
    }
    next = afterRex(code, loaded->placeAt + 4);
    if (std::to_integer<unsigned>(code[next]) != kArithmetic ||
        std::to_integer<unsigned>(code[next + 1]) != (kAddImmediate | loaded->middle) ||
        !matches(code, next + 2, kOne)) {
        return std::nullopt;
    }
    const std::size_t unless = number(code, compared->placeAt);
    const std::size_t index = number(code, loaded->placeAt);
    if (index < ViewRecord::kIndexAt || unless != index - ViewRecord::kIndexAt + ViewRecord::kUnlessAt) {
        return std::nullopt;
    }
    return index - ViewRecord::kIndexAt;
}

// The number that every place of the pattern from begin to end has at numberAt; nothing when there is no such place, or
// two that differ.
std::optional<std::size_t> agreedNumber(std::span<const std::byte> bytes, std::size_t begin, std::size_t end,
                                        std::span<const unsigned> pattern, std::size_t numberAt) {
    std::optional<std::size_t> agreed;
    for (auto place = firstMatch(bytes, begin, end, pattern); place;
         place = firstMatch(bytes, *place + 1, end, pattern)) {
        const std::size_t value = number(bytes, *place + numberAt);
        if (agreed.value_or(value) != value) {
            return std::nullopt;
        }
        agreed = value;
    }
    return agreed;
}

// What the function of the drill's spot reads, when it is the one at this place of the program.
std::optional<AimSpotPlaces> spotPlacesAt(const Program &program, std::size_t function) {
    if (!isCode(program, function, kSpotLength) || !matches(program.bytes, function, kSpotBegins)) {
        return std::nullopt;
    }
    const std::size_t end = function + kSpotLength;
    const std::optional<std::size_t> drill = firstMatch(program.bytes, function, end, kSpotDrill);
    if (!drill) {
        return std::nullopt;
    }
    for (auto load = firstMatch(program.bytes, function, end, kSpotPoint); load;
         load = firstMatch(program.bytes, *load + 1, end, kSpotPoint)) {
        const std::size_t after = *load + kSpotPoint.size();
        const auto aimedLoad = firstMatch(program.bytes, after, after + 1 + kSpotAimed.size(), kSpotAimed);
        if (!aimedLoad) {
            continue;
        }
        const std::size_t aimed = number(program.bytes, *aimedLoad + kSpotAimedAt);
        const std::size_t point = number(program.bytes, *load + kSpotPointAt);
        if (point == aimed + kAimPointAfterAimed) {  // else not the aim's record
            return AimSpotPlaces{.function = function,
                                 .tool = number(program.bytes, *drill + kSpotToolAt),
                                 .aimed = aimed,
                                 .point = point};
        }
    }
    return std::nullopt;
}

// The spot's radius, where the renderer works it out right after it asked for the spot at this place; nothing when the
// distance the radius grows from, its neighbour in the world, is not read there too: two settings of one spot.
std::optional<std::size_t> spotSizeAfter(const Program &program, std::size_t asked) {
    const std::size_t begin = asked + kSpotAsked.size();
    const auto radius = firstMatch(program.bytes, begin, begin + kSpotRadiusWithin + kSpotRadius.size(), kSpotRadius);
    if (!radius) {
        return std::nullopt;
    }
    const std::size_t size = number(program.bytes, *radius + kSpotSizeAt);
    for (auto far = firstMatch(program.bytes, begin, *radius, kSpotFar); far;
         far = firstMatch(program.bytes, *far + 1, *radius, kSpotFar)) {
        if (number(program.bytes, *far + kSpotFarAt) == size + kFloatBytes) {
            return size;
        }
    }
    return std::nullopt;
}

// How far the player reaches with the chain, as its place in the world: what a distance is compared with, and the
// chain's angle read from so far after it. Nothing when no two such places are neighbours, or more than one pair.
std::optional<std::size_t> findChainReach(const Program &program) {
    std::vector<std::size_t> reaches;
    eachMatch(program, kChainReached, [&](std::size_t place) {
        const std::size_t reach = number(program.bytes, place + kChainReachAt);
        if (std::ranges::find(reaches, reach) == reaches.end()) {
            reaches.push_back(reach);
        }
        return true;
    });
    std::optional<std::size_t> found;
    bool agree = true;
    eachMatch(program, kChainAngle, [&](std::size_t place) {
        const std::size_t angle = number(program.bytes, place + kChainAngleAt);
        const std::size_t reach = angle - std::min(angle, kChainAngleAfterReach);
        if (std::ranges::find(reaches, reach) != reaches.end()) {
            agree = found.value_or(reach) == reach;
            found = reach;
        }
        return agree;
    });
    return agree ? found : std::nullopt;
}

// The first part of a step: the long function that begins by calling the second, and marks the step as begun further
// on, at this place. The game calls the second from others too.
std::optional<std::size_t> firstStepPart(const Program &program, std::size_t second, std::size_t marked) {
    constexpr std::byte kCall{0xE8};  // call rip + distance
    constexpr std::size_t kCallBytes = 5;
    std::optional<std::size_t> first;
    eachPlace(program, kCall, kCallBytes, [&](std::size_t place) {
        if (place < marked && reachedFrom(program, place + 1) == second) {
            const std::optional<std::size_t> begins = longFunctionBefore(program, place, kMostPrologue);
            first = begins ? begins : first;  // the places come in order: the last is the nearest
        }
        return true;
    });
    // No other long function begins between the two: the mark is set in this one.
    return first && longFunctionBefore(program, marked, marked - *first + 1) == first ? first : std::nullopt;
}

// Where the game marks a step as begun, in the one place that does.
std::optional<std::size_t> stepMarkedAt(const Program &program, std::size_t begun) {
    std::optional<std::size_t> marked;
    int count = 0;
    eachMatch(program, kStepMarked, [&](std::size_t place) {
        if (number(program.bytes, place + kStepMarkedAt) == begun) {
            marked = place;
            ++count;
        }
        return true;
    });
    return count == 1 ? marked : std::nullopt;
}

// The table of figures, when the code that adds one begins at this place, from after its first REX byte.
std::optional<std::size_t> figureTableAt(const Program &program, std::size_t place) {
    const std::span<const std::byte> bytes = program.bytes;
    const std::size_t afterRoom = place + kFigureRoom.size();
    const auto record = firstMatch(bytes, afterRoom, afterRoom + kReloadBytes + kFigureRecord.size(), kFigureRecord);
    if (!record) {
        return std::nullopt;
    }
    const std::size_t afterRecord = *record + kFigureRecord.size();
    if (!firstMatch(bytes, afterRecord, afterRecord + kReloadBytes + kFigureFilled.size(), kFigureFilled)) {
        return std::nullopt;
    }
    const std::size_t table = number(bytes, *record + kFigureTableAt);
    const bool neighbours = number(bytes, place + kFigureCountAt) == table + kPointerBytes &&
                            number(bytes, place + kFigureRoomAt) == table + 2 * kPointerBytes;
    return neighbours ? std::optional(table) : std::nullopt;
}

// The player's walker, where the game looks it up among the walkers: many places, which must agree.
std::optional<std::size_t> findPlayerWalker(const Program &program) {
    std::optional<std::size_t> player;
    bool agree = true;
    eachMatch(program, kPlayerWalker, [&](std::size_t place) {
        const std::byte operand = program.bytes[place + kPlayerOperandAt];
        const bool indexed = (std::to_integer<unsigned>(operand) & kRegisterMask) == kIndexByte;  // another shape
        if (!indexed && operand == program.bytes[place + kWalkersOperandAt]) {
            const std::size_t found = number(program.bytes, place + kPlayerWalkerAt);
            agree = player.value_or(found) == found;
            player = found;
        }
        return agree;
    });
    return agree ? player : std::nullopt;
}

// The two walk controls, when the code that reads them begins at this place.
std::optional<WalkControls> walkControlsAt(const Program &program, std::size_t place) {
    const std::span<const std::byte> bytes = program.bytes;
    const std::size_t afterAhead = place + kWalkAhead.size();
    const auto right = firstMatch(bytes, afterAhead, afterAhead + kWalkArgumentsBytes + kWalkRight.size(), kWalkRight);
    if (!right) {
        return std::nullopt;
    }
    const std::size_t afterRight = *right + kWalkRight.size();
    const auto call =
        firstMatch(bytes, afterRight, afterRight + kWalkArgumentsBytes + kWalkRightCall.size(), kWalkRightCall);
    if (!call) {
        return std::nullopt;
    }
    const std::size_t afterCall = *call + kWalkRightCall.size();
    if (!firstMatch(bytes, afterCall, afterCall + kWalkYawWithin, kWalkRightKept) ||
        !firstMatch(bytes, afterCall, afterCall + kWalkYawWithin, kWalkYaw)) {
        return std::nullopt;
    }
    const WalkControls found{.reader = reachedFrom(program, place + kWalkAheadCallAt),
                             .ahead = std::to_integer<std::uint8_t>(bytes[place + kWalkControlAt]),
                             .right = std::to_integer<std::uint8_t>(bytes[*right + kWalkControlAt])};
    // One function reads both, and they are two controls: 0 is none to the game.
    const bool sound = isCode(program, found.reader, 1) &&
                       found.reader == reachedFrom(program, *call + kWalkRightCallAt) && found.ahead != found.right &&
                       found.ahead != 0 && found.right != 0;
    return sound ? std::optional(found) : std::nullopt;
}

// The function that selects the parts a mirror shows, from the renderer's one call of it with the arguments the mod
// knows it by.
std::optional<std::size_t> findPartsSelection(const Program &program) {
    std::optional<std::size_t> select;
    int count = 0;
    eachMatch(program, kPartsSelected, [&](std::size_t call) {
        const std::size_t before = call - std::min(call, kPartsArgumentsWithin);
        const auto given = [&](std::span<const unsigned> argument) {
            return firstMatch(program.bytes, before, call, argument).has_value();
        };
        if (given(kPartsCounts) && given(kPartsShadows) && given(kPartsFirsts) && given(kPartsView) &&
            given(kPartsKind)) {
            select = reachedFrom(program, call + kPartsSelectedCallAt);
            ++count;
        }
        return true;
    });
    return select && count == 1 && isLongFunction(program, *select) ? select : std::nullopt;
}

}  // namespace

std::optional<PlayerPlaces> findPlayerPlaces(const Program &program) {
    std::optional<PlayerPlaces> found;
    int count = 0;
    eachPlace(program, std::byte{kFirst[0]}, kFirst.size(), [&](std::size_t place) {
        if (const std::optional<PlayerPlaces> places = placesAt(program.bytes, place)) {
            found = places;
            ++count;
        }
        return true;
    });
    return count == 1 ? found : std::nullopt;
}

std::optional<std::size_t> findViewPlace(const Program &program, std::size_t controls) {
    std::optional<std::size_t> found;
    bool agree = true;
    eachPlace(program, std::byte{kLoad}, kViewLongest, [&](std::size_t place) {
        const std::optional<std::size_t> view = viewAt(program.bytes, place, controls);
        agree = !view || !found || *found == *view;
        found = view ? view : found;
        return agree;
    });
    return agree ? found : std::nullopt;
}

std::optional<std::size_t> findViewRecord(const Program &program) {
    std::optional<std::size_t> found;
    int count = 0;
    eachPlace(program, std::byte{kCompareByte}, kLongestCopy, [&](std::size_t place) {
        if (const std::optional<std::size_t> record = recordAt(program.bytes, place)) {
            found = record;
            ++count;
        }
        return true;
    });
    return count == 1 ? found : std::nullopt;
}

std::optional<DrawListPlaces> findDrawList(const Program &program) {
    const std::optional<std::size_t> place = onlyMatch(program, kDrawListSize);
    if (!place) {
        return std::nullopt;
    }
    const DrawListPlaces found{.list = number(program.bytes, *place + kDrawListAt),
                               .count = number(program.bytes, *place + kDrawCountAt)};
    // The count is the pointer's neighbour, as in every growing list of the game's (and capacity after it).
    return found.count == found.list + kPointerBytes ? std::optional(found) : std::nullopt;
}

std::optional<StepFunctions> findStepFunctions(const Program &program) {
    const std::optional<std::size_t> markRead = onlyMatch(program, kStepBegunRead);
    const std::optional<std::size_t> second =
        markRead ? longFunctionBefore(program, *markRead, kMostPrologue) : std::nullopt;
    if (!second) {
        return std::nullopt;
    }
    const std::size_t begun = number(program.bytes, *markRead + kStepBegunAt);
    const std::optional<std::size_t> marked = stepMarkedAt(program, begun);
    const std::optional<std::size_t> first = marked ? firstStepPart(program, *second, *marked) : std::nullopt;
    if (!first) {
        return std::nullopt;
    }
    StepFunctions found{.first = *first, .second = *second, .between = std::nullopt, .begun = begun};
    if (const std::optional<std::size_t> call = onlyMatch(program, kStepBetweenCalled)) {
        const std::size_t between = reachedFrom(program, *call + kStepBetweenCallAt);
        if (isLongFunction(program, between)) {
            found.between = between;
        }
    }
    return found;
}

std::optional<FigurePlaces> findFigures(const Program &program) {
    std::optional<std::size_t> table;
    int tables = 0;
    eachMatch(program, kFigureRoom, [&](std::size_t place) {
        if (const std::optional<std::size_t> found = figureTableAt(program, place)) {
            table = found;
            ++tables;
        }
        return true;
    });
    const std::optional<std::size_t> player = findPlayerWalker(program);
    if (!table || tables != 1 || !player) {
        return std::nullopt;
    }
    return FigurePlaces{.table = *table, .player = *player};
}

std::optional<RidePlaces> findRides(const Program &program, const DrawListPlaces &list) {
    std::optional<std::size_t> table;
    int noted = 0;
    eachMatch(program, kRiderNoted, [&](std::size_t place) {
        const std::size_t after = place + kRiderNoted.size();
        const auto entry = firstMatch(program.bytes, after, after + kReloadBytes + kRiderEntry.size(), kRiderEntry);
        if (entry && number(program.bytes, place + kRiderDrawCountAt) == list.count &&
            number(program.bytes, *entry + kRiderDrawRoomAt) == list.count + kPointerBytes) {
            table = number(program.bytes, place + kRiderTableAt);
            ++noted;
        }
        return true;
    });
    if (noted != 1) {
        return std::nullopt;
    }
    bool passed = false;
    eachMatch(program, kRidesPassed, [&](std::size_t place) {
        passed = number(program.bytes, place + kRidesTableAt) == *table &&
                 number(program.bytes, place + kRidesCountAt) == *table + kPointerBytes;
        return !passed;
    });
    return passed ? std::optional(RidePlaces{.table = *table}) : std::nullopt;
}

namespace {

// The record of that machine in the table; empty when it has none.
std::span<const std::int64_t> rideRecord(std::span<const std::int64_t> records, std::int32_t machine) {
    constexpr std::size_t kNumbers = kRideRecordBytes / sizeof(std::int64_t);
    for (std::size_t start = 0; start + kNumbers <= records.size(); start += kNumbers) {
        if (records[start + kRideMachineAt / sizeof(std::int64_t)] == machine) {
            return records.subspan(start, kNumbers);
        }
    }
    return {};
}

}  // namespace

std::optional<std::int64_t> riderEntryIn(std::span<const std::int64_t> records, std::int32_t machine) {
    const std::span<const std::int64_t> record = rideRecord(records, machine);
    const std::int64_t entry = record.empty() ? -1 : record[kRideRiderAt / sizeof(std::int64_t)];
    return entry >= 0 ? std::optional(entry) : std::nullopt;
}

bool isRideIn(std::span<const std::int64_t> records, std::int32_t machine) {
    return !rideRecord(records, machine).empty();
}

std::optional<std::size_t> findAimSetter(const Program &program) {
    std::optional<std::size_t> found;
    int count = 0;
    eachMatch(program, kAimSetter, [&](std::size_t place) {
        const std::size_t flag = number(program.bytes, place + kAimFlagAt);
        const std::size_t origin = number(program.bytes, place + kAimOriginAt);
        // The flag is right before the origin: one ray, kept in one piece.
        if (flag < origin && origin - flag <= kMostFlagBeforeOrigin) {
            found = place;
            ++count;
        }
        return true;
    });
    return count == 1 ? found : std::nullopt;
}

std::optional<AimWorkPlaces> findAimWork(const Program &program, std::size_t setter) {
    const std::size_t setterEnd = setter + kAimSetterLength;
    if (!isCode(program, setter, kAimSetterLength)) {
        return std::nullopt;
    }
    const std::optional<std::size_t> call = firstMatch(program.bytes, setter, setterEnd, kAimWorked);
    const std::size_t afterCall = call.value_or(setter) + kAimWorked.size();
    if (!call || !firstMatch(program.bytes, afterCall, std::min(afterCall + kAimKeptWithin, setterEnd), kAimKept)) {
        return std::nullopt;
    }
    const std::size_t function = reachedFrom(program, *call + kAimWorkCallAt);
    if (!isCode(program, function, kAimWorkLength) || !matches(program.bytes, function, kAimWorkBegins)) {
        return std::nullopt;
    }
    const std::size_t end = function + kAimWorkLength;
    const std::optional<std::size_t> tool = agreedNumber(program.bytes, function, end, kAimSpray, kAimSprayToolAt);
    const std::optional<std::size_t> sprayReach =
        agreedNumber(program.bytes, function, end, kAimSprayReach, kAimSprayReachAt);
    const std::optional<std::size_t> chainReach = findChainReach(program);
    if (!tool || !sprayReach || !chainReach) {
        return std::nullopt;
    }
    return AimWorkPlaces{.function = function, .tool = *tool, .sprayReach = *sprayReach, .chainReach = *chainReach};
}

std::optional<WalkControls> findWalkControls(const Program &program) {
    std::optional<WalkControls> found;
    int count = 0;
    eachMatch(program, kWalkAhead, [&](std::size_t place) {
        if (const std::optional<WalkControls> controls = walkControlsAt(program, place)) {
            found = controls;
            ++count;
        }
        return true;
    });
    return count == 1 ? found : std::nullopt;
}

std::optional<AimSpotPlaces> findAimSpot(const Program &program) {
    const std::optional<std::size_t> asked = onlyMatch(program, kSpotAsked);
    const std::optional<std::size_t> size = asked ? spotSizeAfter(program, *asked) : std::nullopt;
    if (!size) {
        return std::nullopt;
    }
    std::optional<AimSpotPlaces> found = spotPlacesAt(program, reachedFrom(program, *asked + kSpotCallAt));
    if (found) {
        found->size = *size;
    }
    return found;
}

std::optional<std::size_t> findShadowMatrix(const Program &program) {
    return onlyMatch(program, kShadowMatrix);
}

std::optional<std::size_t> findMirrorCamera(const Program &program) {
    return onlyMatch(program, kMirrorCamera);
}

std::optional<MirrorDrawPlaces> findMirrorDraws(const Program &program) {
    const std::optional<std::size_t> draw = onlyMatch(program, kMirrorDraw);
    const std::optional<std::size_t> select = findPartsSelection(program);
    if (!draw || !select || !isCode(program, *draw, kMirrorLoopWithin) ||
        !firstMatch(program.bytes, *draw, *draw + kMirrorLoopWithin, kMirrorLoop)) {
        return std::nullopt;
    }
    return MirrorDrawPlaces{.draw = *draw, .select = *select};
}

// Build 27535554: the loop that passes each resolved digital action to the play screen, one byte at a time.
// The action table stores relocated name pointers. Check the adjacent Look Behind row to distinguish other
// references to the name. These are table offsets, independent of the player's assigned devices.
std::optional<ChangeView> findChangeView(const Program &program) {
    constexpr std::array<unsigned, 27> kLoop{0x0F, 0xB6, 0x13, 0x49, 0x8B, 0x4F, 0x28, 0x41, 0xB8,
                                             1,    0,    0,    0,    0xE8, kAny, kAny, kAny, kAny,
                                             0x48, 0x83, 0xC3, 1,    0x48, 0x39, 0xDE, 0x75, 0xE5};
    constexpr std::size_t kDistance = 14;
    const auto loop = onlyMatch(program, kLoop);
    if (!loop) {
        return std::nullopt;
    }
    const auto dispatch = reachedFrom(program, *loop + kDistance);
    if (!isLongFunction(program, dispatch)) {
        return std::nullopt;
    }
    constexpr std::size_t kRow = 0x70;
    constexpr std::size_t kAction = 0x28;
    const auto base = reinterpret_cast<std::uintptr_t>(program.bytes.data());
    const auto named = [&](std::size_t row, std::string_view name) {
        std::uintptr_t pointer = 0;
        std::memcpy(&pointer, &program.bytes[row], sizeof pointer);
        return pointer >= base && pointer - base < program.bytes.size() && textIsAt(program, pointer - base, name);
    };
    std::optional<ChangeView> found;
    for (const Section &section : program.sections) {
        if (section.code || section.begin > program.bytes.size() ||
            section.size > program.bytes.size() - section.begin) {
            continue;
        }
        for (std::size_t offset = 0; offset + kRow + sizeof base <= section.size; offset += sizeof base) {
            const auto row = section.begin + offset;
            if (program.bytes[row + kAction + 1] != std::byte{1} || !named(row, "player.camera") ||
                !named(row + kRow, "player.camera_behind")) {
                continue;
            }
            const auto action = std::to_integer<std::uint8_t>(program.bytes[row + kAction]);
            if (found || action == 0) {
                return std::nullopt;
            }
            found = ChangeView{.dispatch = dispatch, .action = action};
        }
    }
    return found;
}

std::optional<PlayScreenPlaces> findActionWheel(const Program &program) {
    std::optional<PlayScreenPlaces> found;
    int count = 0;
    eachMatch(program, kWheelNamed, [&](std::size_t place) {
        if (textIsAt(program, reachedFrom(program, place + kWheelPlayAt), kPlayText) &&
            textIsAt(program, reachedFrom(program, place + kWheelTextAt), kWheelText)) {
            ++count;
            found = PlayScreenPlaces{.code = place, .wheel = number(program.bytes, place + kWheelAt)};
        }
        return true;
    });
    return count == 1 ? found : std::nullopt;
}

std::string_view machineClass(std::string_view name) {
    const std::size_t cut = name.find_last_of('_');
    if (cut == std::string_view::npos || cut + 1 == name.size()) {
        return name;
    }
    const std::string_view digits = name.substr(cut + 1);
    const bool allDigits = digits.find_first_not_of("0123456789") == std::string_view::npos;
    return allDigits ? name.substr(0, cut) : name;
}

bool looksLikeName(std::string_view name) {
    if (name.empty() || name.size() > kLongestName) {
        return false;
    }
    return name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == std::string_view::npos;
}

}  // namespace dtvr::gamedata
