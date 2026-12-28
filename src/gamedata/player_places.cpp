// player_places.cpp - finding the game's check whether the player walks, and the places it reads.
#include "gamedata/player_places.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace dtvr::gamedata {
namespace {

constexpr int kAny = -1;  // a byte that differs between builds

// cmp dword ptr [rcx + controls], 2; je second  (build 27366926: 83 B9 F0 54 01 00 02 74 0B)
constexpr std::array<int, 9> kFirst{0x83, 0xB9, kAny, kAny, kAny, kAny, 0x02, 0x74, kAny};
constexpr std::size_t kControlsAt = 2;
constexpr std::size_t kJumpAt = 8;  // the jump's distance, from the end of kFirst

// second, up to build 27366926: mov eax, [rcx + index]; test eax, eax; js out; mov r8, [rcx + machines];
// mov rdx, [rcx + machines + 8], the list's begin and end.
constexpr std::array<int, 24> kSecond{0x8B, 0x81, kAny, kAny, kAny, kAny, 0x85, 0xC0, 0x78, kAny, 0x4C, 0x8B,
                                      0x81, kAny, kAny, kAny, kAny, 0x48, 0x8B, 0x91, kAny, kAny, kAny, kAny};
constexpr std::size_t kIndexAt = 2;
constexpr std::size_t kFirstMachineAt = 13;
constexpr std::size_t kEndMachineAt = 20;
// second, from build 27535554 (2026-12-20): mov eax, [rcx + index]; test eax, eax; js out; cmp rax, [rcx + machines +
// 8]; jae out; mov rdx, [rcx + machines], the list's pointer and count.
constexpr std::array<int, 24> kCountedSecond{0x8B, 0x81, kAny, kAny, kAny, kAny, 0x85, 0xC0, 0x78, kAny, 0x48, 0x3B,
                                             0x81, kAny, kAny, kAny, kAny, 0x73, kAny, 0x48, 0x8B, 0x91, kAny, kAny};
constexpr std::size_t kCountAt = 13;
constexpr std::size_t kCountedMachinesAt = 22;
constexpr std::size_t kPointerBytes = 8;

constexpr std::size_t kLongestName = 63;

// mov rdx, [r15 + count]; mov rax, [r15 + list]; lea rdx, [rdx + rdx * 8]; shl rdx, 5 (build 27535554, 0x116907b).
constexpr std::array<int, 22> kDrawListSize{0x49, 0x8B, 0x97, kAny, kAny, kAny, kAny, 0x49, 0x8B, 0x87, kAny,
                                            kAny, kAny, kAny, 0x48, 0x8D, 0x14, 0xD2, 0x48, 0xC1, 0xE2, 0x05};
constexpr std::size_t kDrawCountAt = 3;
constexpr std::size_t kDrawListAt = 10;

// movzx eax, byte [rcx + begun]; mov r12, rcx; mov [rsp + ..], al; test al, al; jne (build 27535554, 0x11ae464).
constexpr std::array<int, 20> kStepBegunRead{0x0F, 0xB6, 0x81, kAny, kAny, kAny, kAny, 0x49, 0x89, 0xCC,
                                             0x88, 0x84, 0x24, kAny, kAny, kAny, kAny, 0x84, 0xC0, 0x75};
constexpr std::size_t kStepBegunAt = 3;

// How the game's long functions begin: push r15; push r14; push r13; push r12; push rbp; push rdi; push rsi; push rbx;
// sub rsp, ...
constexpr std::array<int, 15> kLongFunctionBegins{0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54,
                                                  0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC};
// The farthest such a beginning is before the code that tells the function: the pushes and the saving of ten xmm
// registers take 0x75 bytes (build 27535554).
constexpr std::size_t kMostPrologue = 0x100;

// mov r14, rcx; and rax, -32; mov rbx, rax; call .. (build 27535554, 0x11b3ef5).
constexpr std::array<int, 15> kStepFirstCalls{0x49, 0x89, 0xCE, 0x48, 0x83, 0xE0, 0xE0, 0x48,
                                              0x89, 0xC3, 0xE8, kAny, kAny, kAny, kAny};
constexpr std::size_t kStepFirstCallAt = 11;

// mov rax, [rip + ..]; mov rcx, r14; vmovss [rax], xmm0; call .. (build 27535554, 0x973f2a).
constexpr std::array<int, 19> kStepBetweenCalled{0x48, 0x8B, 0x05, kAny, kAny, kAny, kAny, 0x4C, 0x89, 0xF1,
                                                 0xC5, 0xFA, 0x11, 0x00, 0xE8, kAny, kAny, kAny, kAny};
constexpr std::size_t kStepBetweenCallAt = 15;

// mov rax, [rsi + count]; cmp rax, [rsi + room]; je ..; mov rdi, [rsp + ..]; mov rdx, rax; shl rdx, 5;
// add rdx, [rsi + table]; mov [rdx], rdi; mov rdi, [rsp + ..]; mov [rdx + 8], r13; mov [rdx + 0x10], rdi;
// mov [rdx + 0x18], rbp (build 27535554, 0xeab937).
constexpr std::array<int, 65> kFigureAdded{
    0x48, 0x8B, 0x86, kAny, kAny, kAny, kAny, 0x48, 0x3B, 0x86, kAny, kAny, kAny, kAny, 0x0F, 0x84, kAny,
    kAny, kAny, kAny, 0x48, 0x8B, 0xBC, 0x24, kAny, kAny, kAny, kAny, 0x48, 0x89, 0xC2, 0x48, 0xC1, 0xE2,
    0x05, 0x48, 0x03, 0x96, kAny, kAny, kAny, kAny, 0x48, 0x89, 0x3A, 0x48, 0x8B, 0xBC, 0x24, kAny, kAny,
    kAny, kAny, 0x4C, 0x89, 0x6A, 0x08, 0x48, 0x89, 0x7A, 0x10, 0x48, 0x89, 0x6A, 0x18};
constexpr std::size_t kFigureCountAt = 3;
constexpr std::size_t kFigureRoomAt = 10;
constexpr std::size_t kFigureTableAt = 38;

// cmp rbp, rax; mov rdx, [rsi + draw count]; mov rax, [rsi + table]; lea ecx, [r14 - 1]; sete r8b; mov [rax + r12 +
// 0x10], rdx; cmp rdx, [rsi + draw room] (build 27535554, 0xeac510).
constexpr std::array<int, 37> kRiderNoted{0x48, 0x39, 0xC5, 0x48, 0x8B, 0x96, kAny, kAny, kAny, kAny, 0x48, 0x8B, 0x86,
                                          kAny, kAny, kAny, kAny, 0x41, 0x8D, 0x4E, 0xFF, 0x41, 0x0F, 0x94, 0xC0, 0x4A,
                                          0x89, 0x54, 0x20, 0x10, 0x48, 0x3B, 0x96, kAny, kAny, kAny, kAny};
constexpr std::size_t kRiderDrawCountAt = 6;
constexpr std::size_t kRiderTableAt = 13;
constexpr std::size_t kRiderDrawRoomAt = 33;

// cmp rbx, [rsi + count]; jae ..; mov rdx, rbx; mov rcx, rsi; mov r13, [rsi + table]; call .. (build 27535554,
// 0xe867f1).
constexpr std::array<int, 27> kRidesPassed{0x48, 0x3B, 0x9E, kAny, kAny, kAny, kAny, 0x0F, 0x83,
                                           kAny, kAny, kAny, kAny, 0x48, 0x89, 0xDA, 0x48, 0x89,
                                           0xF1, 0x4C, 0x8B, 0xAE, kAny, kAny, kAny, kAny, 0xE8};
constexpr std::size_t kRidesCountAt = 3;
constexpr std::size_t kRidesTableAt = 22;

// movsxd rdx, dword [rbx + player]; add rdx, [rbx + walkers]; cmp rdx, r8 (build 27535554, 0xe89667 and 47 more).
constexpr std::array<int, 17> kPlayerWalker{0x48, 0x63, 0x93, kAny, kAny, kAny, kAny, 0x48, 0x03,
                                            0x93, kAny, kAny, kAny, kAny, 0x4C, 0x39, 0xC2};
constexpr std::size_t kPlayerWalkerAt = 3;

// The beginning of the function that sets the aim ray (build 27535554, 0xd26380): push rsi; push rbx; sub rsp, ..;
// vmovq xmm4, [r8]; vpinsrq xmm1, xmm4, [r8 + 8], 1; vmulps xmm0, xmm1, xmm1; lea rsi, [rsp + ..]; mov rbx, rcx;
// and rsi, -32; vmovshdup xmm3, xmm0; vmovhlps xmm2, xmm0, xmm0; vaddps xmm0, xmm0, xmm3; vmovss xmm3, [rip + ..];
// vaddps xmm0, xmm0, xmm2; vmovdqu ymm2, [rdx]; vmovdqu [rcx + origin], ymm2; vcomiss xmm3, xmm0; setb al;
// mov [rcx + flag], al.
constexpr std::array<int, 86> kAimSetter{
    0x56, 0x53, 0x48, 0x81, 0xEC, kAny, kAny, kAny, kAny, 0xC4, 0xC1, 0x7A, 0x7E, 0x20, 0xC4, 0xC3, 0xD9, 0x22,
    0x48, 0x08, 0x01, 0xC5, 0xF0, 0x59, 0xC1, 0x48, 0x8D, 0x74, 0x24, kAny, 0x48, 0x89, 0xCB, 0x48, 0x83, 0xE6,
    0xE0, 0xC5, 0xFA, 0x16, 0xD8, 0xC5, 0xF8, 0x12, 0xD0, 0xC5, 0xF8, 0x58, 0xC3, 0xC5, 0xFA, 0x10, 0x1D, kAny,
    kAny, kAny, kAny, 0xC5, 0xF8, 0x58, 0xC2, 0xC5, 0xFE, 0x6F, 0x12, 0xC5, 0xFE, 0x7F, 0x91, kAny, kAny, kAny,
    kAny, 0xC5, 0xF8, 0x2F, 0xD8, 0x0F, 0x92, 0xC0, 0x88, 0x81, kAny, kAny, kAny, kAny};
constexpr std::size_t kAimOriginAt = 69;
constexpr std::size_t kAimFlagAt = 82;

// Further in that function, where it works out what the ray meets (build 27535554, 0xd263fc): mov rdx, rbx (the world);
// mov rcx, rsi (the record to fill); vzeroupper; call work; vmovdqu ymm0, [rsi]; mov rcx, rbx; vmovdqu [rbx + record],
// ymm0.
constexpr std::array<int, 25> kAimWorked{0x48, 0x89, 0xDA, 0x48, 0x89, 0xF1, 0xC5, 0xF8, 0x77, 0xE8, kAny, kAny, kAny,
                                         kAny, 0xC5, 0xFE, 0x6F, 0x06, 0x48, 0x89, 0xD9, 0xC5, 0xFE, 0x7F, 0x83};
constexpr std::size_t kAimWorkCallAt = 10;      // the call's distance, from the 4 bytes' end
constexpr std::size_t kAimSetterLength = 0xC0;  // bytes of the setter that hold it (0x95 in build 27535554)

// The function called there (build 27535554, 0xd258d0): push r15; push r14; push rdi; push rsi; push rbx; sub rsp, ..
constexpr std::array<int, 10> kAimWorkBegins{0x41, 0x57, 0x41, 0x56, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC};
// In it: cmp dword [rsi + tool], 8 (the spray can); vpxor xmm0, xmm0, xmm0.
constexpr std::array<int, 11> kAimSpray{0x83, 0xBE, kAny, kAny, kAny, kAny, 0x08, 0xC5, 0xF9, 0xEF, 0xC0};
constexpr std::size_t kAimSprayToolAt = 2;
// And where it is the spray can's: vmovss xmm6, [rsi + reach]; mov eax, -1; lea r8, [rsp + ..].
constexpr std::array<int, 17> kAimSprayReach{0xC5, 0xFA, 0x10, 0xB6, kAny, kAny, kAny, kAny, 0xB8,
                                             0xFF, 0xFF, 0xFF, 0xFF, 0x4C, 0x8D, 0x84, 0x24};
constexpr std::size_t kAimSprayReachAt = 4;
constexpr std::size_t kAimWorkLength = 0x600;  // bytes of the function that hold both (0x4ef in build 27535554)

// Where the chain's code compares a distance with its reach (build 27535554, 0x124a268 and three more): vsqrtsd xmm0,
// xmm0, xmm0; vcvtsd2ss xmm0, xmm0, xmm0; vcomiss xmm0, [rbx + reach].
constexpr std::array<int, 16> kChainReached{0xC5, 0xFB, 0x51, 0xC0, 0xC5, 0xFB, 0x5A, 0xC0,
                                            0xC5, 0xF8, 0x2F, 0x83, kAny, kAny, kAny, kAny};
constexpr std::size_t kChainReachAt = 12;
// Where it loads the angle around the ray its targets are looked for in, `chain.look_deg` (build 27535554, 0xe4cab0):
// vmovss xmm2, [rcx + angle]; jmp back.
constexpr std::array<int, 13> kChainAngle{0xC5, 0xFA, 0x10, 0x91, kAny, kAny, kAny, kAny, 0xE9, kAny, 0xFF, 0xFF, 0xFF};
constexpr std::size_t kChainAngleAt = 4;
constexpr std::size_t kChainAngleAfterReach = 0x1C;  // in the settings' block, as the game reads them one by one

// Where the play screen reads the two walk controls and takes its camera's yaw for them (build 27535554, 0x97ac25):
// mov edx, ahead; mov rcx, rdi; call reader; mov r9, rbp; mov r8d, r12d; mov edx, right; mov rcx, rdi;
// vmovups xmm8, xmm0; call reader; vmovups xmm6, xmm0; lea r8, [rsp + ..]; vmovss xmm0, [r14 + yaw];
// lea rdx, [rsp + ..]; call (sine and cosine).
constexpr std::array<int, 66> kWalkRead{
    0xBA, kAny, 0x00, 0x00, 0x00, 0x48, 0x89, 0xF9, 0xE8, kAny, kAny, kAny, kAny, 0x49, 0x89, 0xE9, 0x45,
    0x89, 0xE0, 0xBA, kAny, 0x00, 0x00, 0x00, 0x48, 0x89, 0xF9, 0xC5, 0x78, 0x10, 0xC0, 0xE8, kAny, kAny,
    kAny, kAny, 0xC5, 0xF8, 0x10, 0xF0, 0x4C, 0x8D, 0x84, 0x24, kAny, kAny, kAny, kAny, 0xC4, 0xC1, 0x7A,
    0x10, 0x86, kAny, kAny, kAny, kAny, 0x48, 0x8D, 0x94, 0x24, kAny, kAny, kAny, kAny, 0xE8};
constexpr std::size_t kWalkAheadAt = 1;
constexpr std::size_t kWalkAheadCallAt = 9;  // the call's distance, from the 4 bytes' end
constexpr std::size_t kWalkRightAt = 20;
constexpr std::size_t kWalkRightCallAt = 32;  // the same

// Where the renderer asks for the drill's spot and works out its radius (build 27535554, 0xcbce70): lea rdx, [rsi +
// 0x80]; lea r8, [rsp + ..]; mov rcx, rbp; call spot; test al, al; je ..; vmovupd ymm1, [rsi + 0x80]; vsubpd ymm1,
// ymm1, [r14] (from the camera); vxorps; vmovss xmm5, [rip + ..]; vcvtpd2ps; the length (six instructions); vmovss
// xmm3, [rbp + far]; vmaxss; vmovss; vsqrtss; vdivss; vmaxss xmm0, xmm0, xmm6; vmulss xmm0, xmm0, [rbp + size];
// vinsertps xmm1, xmm1, xmm0, 0x30.
constexpr std::array<int, 122> kSpotAsked{
    0x48, 0x8D, 0x96, 0x80, 0x00, 0x00, 0x00, 0x4C, 0x8D, 0x84, 0x24, kAny, kAny, kAny, kAny, 0x48, 0x89, 0xE9,
    0xE8, kAny, kAny, kAny, kAny, 0x84, 0xC0, 0x0F, 0x84, kAny, kAny, kAny, kAny, 0xC5, 0xFD, 0x10, 0x8E, 0x80,
    0x00, 0x00, 0x00, 0xC4, 0xC1, 0x75, 0x5C, 0x0E, 0xC5, 0xD8, 0x57, 0xE4, 0xC5, 0xFA, 0x10, 0x2D, kAny, kAny,
    kAny, kAny, 0xC5, 0xFD, 0x5A, 0xC9, 0xC5, 0xF0, 0x59, 0xD1, 0xC5, 0xFA, 0x16, 0xC2, 0xC5, 0xE8, 0x12, 0xDA,
    0xC5, 0xF8, 0x58, 0xC2, 0xC5, 0xF8, 0x58, 0xC3, 0xC5, 0xFA, 0x10, 0x9D, kAny, kAny, kAny, kAny, 0xC5, 0xD2,
    0x5F, 0xD3, 0xC5, 0xDA, 0x10, 0xC0, 0xC5, 0xFA, 0x51, 0xC0, 0xC5, 0xFA, 0x5E, 0xC2, 0xC5, 0xFA, 0x5F, 0xC6,
    0xC5, 0xFA, 0x59, 0x85, kAny, kAny, kAny, kAny, 0xC4, 0xE3, 0x71, 0x21, 0xC8, 0x30};
constexpr std::size_t kSpotCallAt = 19;  // the call's distance, from the 4 bytes' end
constexpr std::size_t kSpotFarAt = 84;
constexpr std::size_t kSpotSizeAt = 112;

// The function's beginning (build 27535554, 0xdc1ce0): push rbp; push rdi; push rsi; push rbx; sub rsp, ..; lea rsi,
// [rsp + ..]; mov rbx, rcx (the world); mov rdi, rdx (the point); mov rbp, r8 (whether it is good).
constexpr std::array<int, 25> kSpotBegins{0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC, kAny, kAny, kAny, kAny, 0x48, 0x8D,
                                          0x74, 0x24, kAny, 0x48, 0x89, 0xCB, 0x48, 0x89, 0xD7, 0x4C, 0x89, 0xC5};
// In it: cmp dword [rbx + tool], 4 (the drill); jne.
constexpr std::array<int, 9> kSpotDrill{0x83, 0xBB, kAny, kAny, kAny, kAny, 0x04, 0x0F, 0x85};
constexpr std::size_t kSpotToolAt = 2;
// And, where the drill has no place: mov byte [rbp], 0; vmovdqu ymm0, [rbx + point]; movzx r9d, byte [rbx + aimed];
// vmovdqu [rdi], ymm0.
constexpr std::array<int, 24> kSpotOfAim{0xC6, 0x45, 0x00, 0x00, 0xC5, 0xFE, 0x6F, 0x83, kAny, kAny, kAny, kAny,
                                         0x44, 0x0F, 0xB6, 0x8B, kAny, kAny, kAny, kAny, 0xC5, 0xFE, 0x7F, 0x07};
constexpr std::size_t kSpotPointAt = 8;
constexpr std::size_t kSpotAimedAt = 16;
constexpr std::size_t kSpotLength = 0x130;  // bytes of the function that hold all three (0x116 in build 27535554)
constexpr std::size_t kAimPointAfterAimed = 0x20;  // in the aim's record: the byte first, the point 0x20 after
constexpr std::size_t kFloatBytes = 4;

// The beginning of the function that works out a shadow map's matrix (build 27535554, 0xc63de0): sub rsp, 0x108; xmm6
// to xmm13 kept; vmovss xmm6, [rsp + 0x130] (the fifth argument, the map's width); vmovq xmm9, [rdx] (the light's way,
// the second); vmulss xmm6, xmm6, [rip + 0.5].
constexpr std::array<int, 100> kShadowMatrix{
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
constexpr std::array<int, 130> kMirrorCamera{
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
constexpr std::array<int, 144> kMirrorDraw{
    0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC, 0xC8, 0x09, 0x00,
    0x00, 0xC5, 0xF8, 0x11, 0xB4, 0x24, 0x50, 0x09, 0x00, 0x00, 0xC5, 0xF8, 0x11, 0xBC, 0x24, 0x60, 0x09, 0x00,
    0x00, 0xC5, 0x78, 0x11, 0x84, 0x24, 0x70, 0x09, 0x00, 0x00, 0xC5, 0x78, 0x11, 0x8C, 0x24, 0x80, 0x09, 0x00,
    0x00, 0xC5, 0x78, 0x11, 0x94, 0x24, 0x90, 0x09, 0x00, 0x00, 0xC5, 0x78, 0x11, 0x9C, 0x24, 0xA0, 0x09, 0x00,
    0x00, 0xC5, 0x78, 0x11, 0xA4, 0x24, 0xB0, 0x09, 0x00, 0x00, 0x4C, 0x8B, 0xBC, 0x24, 0x30, 0x0A, 0x00, 0x00,
    0x4C, 0x89, 0x8C, 0x24, 0x28, 0x0A, 0x00, 0x00, 0x48, 0x89, 0xCB, 0x48, 0x89, 0xD6, 0x4C, 0x89, 0xC5, 0x48,
    0x83, 0xB9, 0xF0, 0x0A, 0x00, 0x00, 0x00, 0x0F, 0x84, kAny, kAny, kAny, kAny, 0xC5, 0xFA, 0x10, 0x05, kAny,
    kAny, kAny, kAny, 0xC5, 0xFA, 0x10, 0x91, 0x5C, 0x06, 0x00, 0x00, 0x48, 0x8B, 0x91, 0x58, 0x0B, 0x00, 0x00};
// Its loop over them, so far on: imul r10, r13, 0x170 (an entry's bytes); mov rdx, [rsp + 0xa28]; mov r8d, 0x850 (a
// view block's bytes); mov rcx, r12; add r10, [rbx + 0xae8] (the first entry).
constexpr std::size_t kMirrorLoopAt = 0x3a0;
constexpr std::array<int, 31> kMirrorLoop{0x4D, 0x69, 0xD5, 0x70, 0x01, 0x00, 0x00, 0x48, 0x8B, 0x94, 0x24,
                                          0x28, 0x0A, 0x00, 0x00, 0x41, 0xB8, 0x50, 0x08, 0x00, 0x00, 0x4C,
                                          0x89, 0xE1, 0x4C, 0x03, 0x93, 0xE8, 0x0A, 0x00, 0x00};

// How the function that selects the machines' parts begins (0xc80c90): eight registers kept; sub rsp, 0x838; xmm6 to
// xmm15 kept; its sixth, tenth and fifth arguments read, and its third kept.
constexpr std::array<int, 146> kPartsSelection{
    0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xEC, 0x38, 0x08, 0x00, 0x00,
    0xC5, 0xF8, 0x11, 0xB4, 0x24, 0x90, 0x07, 0x00, 0x00, 0xC5, 0xF8, 0x11, 0xBC, 0x24, 0xA0, 0x07, 0x00, 0x00, 0xC5,
    0x78, 0x11, 0x84, 0x24, 0xB0, 0x07, 0x00, 0x00, 0xC5, 0x78, 0x11, 0x8C, 0x24, 0xC0, 0x07, 0x00, 0x00, 0xC5, 0x78,
    0x11, 0x94, 0x24, 0xD0, 0x07, 0x00, 0x00, 0xC5, 0x78, 0x11, 0x9C, 0x24, 0xE0, 0x07, 0x00, 0x00, 0xC5, 0x78, 0x11,
    0xA4, 0x24, 0xF0, 0x07, 0x00, 0x00, 0xC5, 0x78, 0x11, 0xAC, 0x24, 0x00, 0x08, 0x00, 0x00, 0xC5, 0x78, 0x11, 0xB4,
    0x24, 0x10, 0x08, 0x00, 0x00, 0xC5, 0x78, 0x11, 0xBC, 0x24, 0x20, 0x08, 0x00, 0x00, 0xC5, 0xF9, 0xEF, 0xC0, 0x4C,
    0x8B, 0xB4, 0x24, 0xA8, 0x08, 0x00, 0x00, 0x44, 0x8B, 0xA4, 0x24, 0xC8, 0x08, 0x00, 0x00, 0xC5, 0xFA, 0x10, 0xB4,
    0x24, 0xA0, 0x08, 0x00, 0x00, 0x4C, 0x89, 0x84, 0x24, 0x90, 0x08, 0x00, 0x00};

// Where the play screen names what the player is in, for the F8 dump (build 27535554, 0x97e9f9): lea rdx, [rip +
// "play"]; cmp byte [rsp + wheel], 0; lea rax, [rip + "wheel"]; cmovne rdx, rax.
constexpr std::array<int, 26> kWheelNamed{0x48, 0x8D, 0x15, kAny, kAny, kAny, kAny, 0x80, 0xBC, 0x24, kAny, kAny, kAny,
                                          kAny, 0x00, 0x48, 0x8D, 0x05, kAny, kAny, kAny, kAny, 0x48, 0x0F, 0x45, 0xD0};
constexpr std::size_t kWheelPlayAt = 3;  // the text's distance, from the 4 bytes' end
constexpr std::size_t kWheelAt = 10;
constexpr std::size_t kWheelTextAt = 18;  // the same
constexpr std::string_view kPlayText = "play";
constexpr std::string_view kWheelText = "wheel";

bool matches(std::span<const std::byte> bytes, std::size_t place, std::span<const int> pattern) {
    if (place + pattern.size() > bytes.size()) {
        return false;
    }
    for (std::size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] != kAny && std::to_integer<int>(bytes[place + i]) != pattern[i]) {
            return false;
        }
    }
    return true;
}

std::uint32_t number(std::span<const std::byte> bytes, std::size_t place) {
    std::uint32_t value = 0;
    for (std::size_t i = 0; i < sizeof value; ++i) {
        value |= std::to_integer<std::uint32_t>(bytes[place + i]) << (8U * i);
    }
    return value;
}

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

// mov r32, [r64 + view]; sub that r32, 1; js  (build 27366926: 8B 96 00 55 01 00 83 EA 01 0F 88)
constexpr unsigned kLoad = 0x8B;
constexpr unsigned kModMask = 0xC0;
constexpr unsigned kBaseAndPlace = 0x80;  // ModRM mod 10: a base register and a 32-bit place
constexpr unsigned kRegisterMask = 7;
constexpr unsigned kRegisterShift = 3;
constexpr unsigned kIndexByte = 4;             // r/m 100: an index byte follows, another shape
constexpr unsigned kSubtractImmediate = 0xE8;  // 83 /5 on a register: sub r32, imm8
constexpr std::array<int, 5> kTakeOneJump{0x83, kAny, 0x01, 0x0F, 0x88};
constexpr std::size_t kViewPlaceAt = 2;
constexpr std::size_t kTakeOneAt = 6;
constexpr std::size_t kSubtractedAt = 7;
constexpr std::size_t kViewLength = kTakeOneAt + kTakeOneJump.size();

// The view's place, when the load of it begins at this byte of a section.
std::optional<std::size_t> viewAt(std::span<const std::byte> code, std::size_t place, std::size_t controls) {
    const auto modrm = std::to_integer<unsigned>(code[place + 1]);
    if (std::to_integer<unsigned>(code[place]) != kLoad || (modrm & kModMask) != kBaseAndPlace ||
        (modrm & kRegisterMask) == kIndexByte || !matches(code, place + kTakeOneAt, kTakeOneJump)) {
        return std::nullopt;
    }
    const unsigned loaded = (modrm >> kRegisterShift) & kRegisterMask;
    if (std::to_integer<unsigned>(code[place + kSubtractedAt]) != (kSubtractImmediate | loaded)) {
        return std::nullopt;
    }
    const std::size_t view = number(code, place + kViewPlaceAt);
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
    constexpr unsigned kRexFirst = 0x40;
    constexpr unsigned kRexLast = 0x4F;
    const auto number = std::to_integer<unsigned>(value);
    return number >= kRexFirst && number <= kRexLast;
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
    constexpr std::array<int, 3> kZeroJumpIfNot{0x00, 0x0F, 0x85};
    constexpr std::size_t kJumpBytes = 4;
    constexpr unsigned kArithmetic = 0x83;    // with a byte
    constexpr unsigned kAddImmediate = 0xC0;  // 83 /0 on a register
    constexpr std::array<int, 1> kOne{0x01};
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

// Calls visit(code, place) for each place in the code sections where this byte is and length bytes follow, until it
// says false. The library's find goes through the code many bytes at a time: a search of every byte took most of a
// second at the game's start (log of 2026-12-19).
template <class Visit>
void eachPlace(const Program &program, std::byte first, std::size_t length, Visit visit) {
    for (const Section &section : program.sections) {
        if (!section.code || section.begin + section.size > program.bytes.size() || section.size < length) {
            continue;
        }
        const std::span<const std::byte> code = program.bytes.subspan(section.begin, section.size);
        const auto last = code.end() - static_cast<std::ptrdiff_t>(length) + 1;  // one past the last place to look
        for (auto found = std::find(code.begin(), last, first); found != last;
             found = std::find(found + 1, last, first)) {
            if (!visit(code, static_cast<std::size_t>(found - code.begin()))) {
                return;
            }
        }
    }
}

// The first place from begin, before end, where the pattern is.
std::optional<std::size_t> firstMatch(std::span<const std::byte> bytes, std::size_t begin, std::size_t end,
                                      std::span<const int> pattern) {
    for (std::size_t place = begin; place + pattern.size() <= end; ++place) {
        if (matches(bytes, place, pattern)) {
            return place;
        }
    }
    return std::nullopt;
}

bool isCode(const Program &program, std::size_t place, std::size_t length) {
    return std::ranges::any_of(program.sections, [&](const Section &section) {
        return section.code && section.begin + section.size <= program.bytes.size() && place >= section.begin &&
               place + length <= section.begin + section.size;
    });
}

// What the function of the drill's spot reads, when it is the one at this place of the program.
std::optional<AimSpotPlaces> spotPlacesAt(const Program &program, std::size_t function) {
    if (!isCode(program, function, kSpotLength) || !matches(program.bytes, function, kSpotBegins)) {
        return std::nullopt;
    }
    const std::size_t end = function + kSpotLength;
    const std::optional<std::size_t> drill = firstMatch(program.bytes, function, end, kSpotDrill);
    const std::optional<std::size_t> ofAim = firstMatch(program.bytes, function, end, kSpotOfAim);
    if (!drill || !ofAim) {
        return std::nullopt;
    }
    const std::size_t aimed = number(program.bytes, *ofAim + kSpotAimedAt);
    const std::size_t point = number(program.bytes, *ofAim + kSpotPointAt);
    if (point != aimed + kAimPointAfterAimed) {
        return std::nullopt;  // not the aim's record
    }
    return AimSpotPlaces{
        .function = function, .tool = number(program.bytes, *drill + kSpotToolAt), .aimed = aimed, .point = point};
}

// Whether this text, with the zero that ends it, is at this place of the program, in one of its sections.
bool textIsAt(const Program &program, std::size_t place, std::string_view text) {
    const std::size_t length = text.size() + 1;
    const bool inSection = std::ranges::any_of(program.sections, [&](const Section &section) {
        return place >= section.begin && place + length <= section.begin + section.size;
    });
    if (!inSection || place + length > program.bytes.size()) {
        return false;
    }
    const std::span<const std::byte> bytes = program.bytes.subspan(place, length);
    return std::ranges::equal(bytes.first(text.size()), text,
                              [](std::byte byte, char letter) { return std::to_integer<char>(byte) == letter; }) &&
           bytes.back() == std::byte{0};
}

// How far the player reaches with the chain, as its place in the world: what a distance is compared with, and the
// chain's angle loaded from so far after it. Nothing when no two such places are neighbours, or more than one pair.
std::optional<std::size_t> findChainReach(const Program &program) {
    std::vector<std::size_t> reaches;
    std::vector<std::size_t> angles;
    eachPlace(program, std::byte{kChainReached[0]}, kChainReached.size(),
              [&](std::span<const std::byte> code, std::size_t place) {
                  if (matches(code, place, kChainReached)) {
                      reaches.push_back(number(code, place + kChainReachAt));
                  } else if (matches(code, place, kChainAngle)) {
                      angles.push_back(number(code, place + kChainAngleAt));
                  }
                  return true;
              });
    std::optional<std::size_t> found;
    for (const std::size_t reach : reaches) {
        if (std::ranges::find(angles, reach + kChainAngleAfterReach) == angles.end()) {
            continue;
        }
        if (found && *found != reach) {
            return std::nullopt;
        }
        found = reach;
    }
    return found;
}

}  // namespace

std::optional<PlayerPlaces> findPlayerPlaces(const Program &program) {
    std::optional<PlayerPlaces> found;
    int count = 0;
    eachPlace(program, std::byte{kFirst[0]}, kFirst.size(), [&](std::span<const std::byte> code, std::size_t place) {
        if (const std::optional<PlayerPlaces> places = placesAt(code, place)) {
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
    eachPlace(program, std::byte{kLoad}, kViewLength, [&](std::span<const std::byte> code, std::size_t place) {
        const std::optional<std::size_t> view = viewAt(code, place, controls);
        agree = !view || !found || *found == *view;
        found = view ? view : found;
        return agree;
    });
    return agree ? found : std::nullopt;
}

std::optional<std::size_t> findViewRecord(const Program &program) {
    std::optional<std::size_t> found;
    int count = 0;
    eachPlace(program, std::byte{kCompareByte}, kLongestCopy, [&](std::span<const std::byte> code, std::size_t place) {
        if (const std::optional<std::size_t> record = recordAt(code, place)) {
            found = record;
            ++count;
        }
        return true;
    });
    return count == 1 ? found : std::nullopt;
}

std::optional<DrawListPlaces> findDrawList(const Program &program) {
    std::optional<DrawListPlaces> found;
    int count = 0;
    eachPlace(program, std::byte{kDrawListSize[0]}, kDrawListSize.size(),
              [&](std::span<const std::byte> code, std::size_t place) {
                  if (matches(code, place, kDrawListSize)) {
                      found = DrawListPlaces{.list = number(code, place + kDrawListAt),
                                             .count = number(code, place + kDrawCountAt)};
                      ++count;
                  }
                  return true;
              });
    // The count is the pointer's neighbour, as in every growing list of the game's (and capacity after it).
    const bool neighbours = found && found->count == found->list + kPointerBytes;
    return count == 1 && neighbours ? found : std::nullopt;
}

namespace {

// A place in the program's code, as a place in the whole.
std::size_t inProgram(const Program &program, std::span<const std::byte> code, std::size_t place) {
    return static_cast<std::size_t>(code.data() - program.bytes.data()) + place;
}

// Where the call whose distance is at this place goes: the distance is from its end, and counts both ways.
std::size_t calledFrom(const Program &program, std::size_t distanceAt) {
    const auto end = static_cast<std::uint32_t>(distanceAt + sizeof(std::uint32_t));
    return end + number(program.bytes, distanceAt);  // the 32 bits wrap
}

// The only place of the pattern in the code, in the whole program.
std::optional<std::size_t> onlyMatch(const Program &program, std::span<const int> pattern) {
    std::optional<std::size_t> found;
    int count = 0;
    eachPlace(program, std::byte{static_cast<std::uint8_t>(pattern[0])}, pattern.size(),
              [&](std::span<const std::byte> code, std::size_t place) {
                  if (matches(code, place, pattern)) {
                      found = inProgram(program, code, place);
                      ++count;
                  }
                  return true;
              });
    return count == 1 ? found : std::nullopt;
}

// The beginning of the long function this place is in the prologue of: the last one before it, not far.
std::optional<std::size_t> beginningBefore(const Program &program, std::size_t place) {
    const std::size_t from = place > kMostPrologue ? place - kMostPrologue : 0;
    std::optional<std::size_t> found;
    for (std::size_t at = from; at < place; ++at) {
        if (isCode(program, at, kLongFunctionBegins.size()) && matches(program.bytes, at, kLongFunctionBegins)) {
            found = at;
        }
    }
    return found;
}

}  // namespace

std::optional<StepFunctions> findStepFunctions(const Program &program) {
    const std::optional<std::size_t> markRead = onlyMatch(program, kStepBegunRead);
    const std::optional<std::size_t> second = markRead ? beginningBefore(program, *markRead) : std::nullopt;
    const std::optional<std::size_t> firstCalls = onlyMatch(program, kStepFirstCalls);
    const std::optional<std::size_t> first = firstCalls ? beginningBefore(program, *firstCalls) : std::nullopt;
    if (!first || !second || calledFrom(program, *firstCalls + kStepFirstCallAt) != *second) {
        return std::nullopt;
    }
    StepFunctions found{.first = *first,
                        .second = *second,
                        .between = std::nullopt,
                        .begun = number(program.bytes, *markRead + kStepBegunAt)};
    if (const std::optional<std::size_t> call = onlyMatch(program, kStepBetweenCalled)) {
        const std::size_t between = calledFrom(program, *call + kStepBetweenCallAt);
        if (isCode(program, between, kLongFunctionBegins.size()) &&
            matches(program.bytes, between, kLongFunctionBegins)) {
            found.between = between;
        }
    }
    return found;
}

std::optional<FigurePlaces> findFigures(const Program &program) {
    std::optional<std::size_t> table;
    int tables = 0;
    eachPlace(program, std::byte{kFigureAdded[0]}, kFigureAdded.size(),
              [&](std::span<const std::byte> code, std::size_t place) {
                  if (matches(code, place, kFigureAdded)) {
                      const std::size_t start = number(code, place + kFigureTableAt);
                      const bool neighbours = number(code, place + kFigureCountAt) == start + kPointerBytes &&
                                              number(code, place + kFigureRoomAt) == start + 2 * kPointerBytes;
                      table = neighbours ? std::optional(start) : std::nullopt;
                      ++tables;
                  }
                  return true;
              });
    std::optional<std::size_t> player;
    bool agree = true;
    eachPlace(program, std::byte{kPlayerWalker[0]}, kPlayerWalker.size(),
              [&](std::span<const std::byte> code, std::size_t place) {
                  if (matches(code, place, kPlayerWalker)) {
                      const std::size_t found = number(code, place + kPlayerWalkerAt);
                      agree = !player || *player == found;
                      player = found;
                  }
                  return agree;
              });
    if (tables != 1 || !table || !player || !agree) {
        return std::nullopt;
    }
    return FigurePlaces{.table = *table, .player = *player};
}

std::optional<RidePlaces> findRides(const Program &program, const DrawListPlaces &list) {
    std::optional<std::size_t> table;
    int noted = 0;
    eachPlace(program, std::byte{kRiderNoted[0]}, kRiderNoted.size(),
              [&](std::span<const std::byte> code, std::size_t place) {
                  if (matches(code, place, kRiderNoted)) {
                      const bool ofList = number(code, place + kRiderDrawCountAt) == list.count &&
                                          number(code, place + kRiderDrawRoomAt) == list.count + kPointerBytes;
                      table = ofList ? std::optional(number(code, place + kRiderTableAt)) : std::nullopt;
                      ++noted;
                  }
                  return true;
              });
    if (noted != 1 || !table) {
        return std::nullopt;
    }
    bool agree = false;
    int passed = 0;
    eachPlace(program, std::byte{kRidesPassed[0]}, kRidesPassed.size(),
              [&](std::span<const std::byte> code, std::size_t place) {
                  if (matches(code, place, kRidesPassed)) {
                      agree = number(code, place + kRidesTableAt) == *table &&
                              number(code, place + kRidesCountAt) == *table + kPointerBytes;
                      ++passed;
                  }
                  return true;
              });
    return passed == 1 && agree ? std::optional(RidePlaces{.table = *table}) : std::nullopt;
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
    eachPlace(program, std::byte{kAimSetter[0]}, kAimSetter.size(),
              [&](std::span<const std::byte> code, std::size_t place) {
                  // The flag is the origin's neighbour: one ray, kept in one piece.
                  if (matches(code, place, kAimSetter) &&
                      number(code, place + kAimFlagAt) + kPointerBytes == number(code, place + kAimOriginAt)) {
                      found = static_cast<std::size_t>(code.data() - program.bytes.data()) + place;
                      ++count;
                  }
                  return true;
              });
    return count == 1 ? found : std::nullopt;
}

std::optional<AimWorkPlaces> findAimWork(const Program &program, std::size_t setter) {
    if (!isCode(program, setter, kAimSetterLength)) {
        return std::nullopt;
    }
    const std::optional<std::size_t> call = firstMatch(program.bytes, setter, setter + kAimSetterLength, kAimWorked);
    if (!call) {
        return std::nullopt;
    }
    // A call's distance is from its end, and counts both ways: the 32 bits wrap.
    const auto callEnd = static_cast<std::uint32_t>(*call + kAimWorkCallAt + sizeof(std::uint32_t));
    const std::uint32_t function = callEnd + number(program.bytes, *call + kAimWorkCallAt);
    if (!isCode(program, function, kAimWorkLength) || !matches(program.bytes, function, kAimWorkBegins)) {
        return std::nullopt;
    }
    const std::size_t end = function + kAimWorkLength;
    const std::optional<std::size_t> spray = firstMatch(program.bytes, function, end, kAimSpray);
    const std::optional<std::size_t> sprayReach = firstMatch(program.bytes, function, end, kAimSprayReach);
    const std::optional<std::size_t> chainReach = findChainReach(program);
    if (!spray || !sprayReach || !chainReach) {
        return std::nullopt;
    }
    return AimWorkPlaces{.function = function,
                         .tool = number(program.bytes, *spray + kAimSprayToolAt),
                         .sprayReach = number(program.bytes, *sprayReach + kAimSprayReachAt),
                         .chainReach = *chainReach};
}

std::optional<WalkControls> findWalkControls(const Program &program) {
    std::optional<WalkControls> found;
    int count = 0;
    eachPlace(program, std::byte{kWalkRead[0]}, kWalkRead.size(),
              [&](std::span<const std::byte> code, std::size_t place) {
                  if (!matches(code, place, kWalkRead)) {
                      return true;
                  }
                  ++count;
                  // A call's distance is from its end, and counts both ways: the 32 bits wrap.
                  const auto called = [&](std::size_t distanceAt) {
                      const std::size_t start = static_cast<std::size_t>(code.data() - program.bytes.data());
                      const auto end = static_cast<std::uint32_t>(start + place + distanceAt + sizeof(std::uint32_t));
                      const std::uint32_t target = end + number(code, place + distanceAt);
                      return std::size_t{target};
                  };
                  const std::size_t reader = called(kWalkAheadCallAt);
                  const auto ahead = std::to_integer<std::uint8_t>(code[place + kWalkAheadAt]);
                  const auto right = std::to_integer<std::uint8_t>(code[place + kWalkRightAt]);
                  const bool inCode = std::ranges::any_of(program.sections, [&](const Section &section) {
                      return section.code && reader >= section.begin && reader < section.begin + section.size;
                  });
                  // One function reads both, and they are two controls: 0 is none to the game.
                  const bool sound =
                      inCode && reader == called(kWalkRightCallAt) && ahead != right && ahead != 0 && right != 0;
                  found = sound ? std::optional(WalkControls{.reader = reader, .ahead = ahead, .right = right})
                                : std::nullopt;
                  return true;
              });
    return count == 1 ? found : std::nullopt;
}

std::optional<AimSpotPlaces> findAimSpot(const Program &program) {
    std::optional<AimSpotPlaces> found;
    int count = 0;
    eachPlace(program, std::byte{kSpotAsked[0]}, kSpotAsked.size(),
              [&](std::span<const std::byte> code, std::size_t place) {
                  if (!matches(code, place, kSpotAsked)) {
                      return true;
                  }
                  ++count;
                  // A call's distance is from its end, and counts both ways: the 32 bits wrap.
                  const std::size_t start = static_cast<std::size_t>(code.data() - program.bytes.data());
                  const auto end = static_cast<std::uint32_t>(start + place + kSpotCallAt + sizeof(std::uint32_t));
                  const std::uint32_t function = end + number(code, place + kSpotCallAt);
                  found = spotPlacesAt(program, function);
                  const std::size_t size = number(code, place + kSpotSizeAt);
                  // The distance the radius grows from is the radius's neighbour: two settings of one spot.
                  if (found && number(code, place + kSpotFarAt) == size + kFloatBytes) {
                      found->size = size;
                  } else {
                      found.reset();
                  }
                  return true;
              });
    return count == 1 ? found : std::nullopt;
}

namespace {

// Where the one function that begins so is, from the start of the program; nothing when there is none, or more.
std::optional<std::size_t> onlyPlaceOf(const Program &program, std::span<const int> beginning) {
    std::optional<std::size_t> found;
    int count = 0;
    eachPlace(program, std::byte{static_cast<unsigned char>(beginning[0])}, beginning.size(),
              [&](std::span<const std::byte> code, std::size_t place) {
                  if (matches(code, place, beginning)) {
                      found = static_cast<std::size_t>(code.data() - program.bytes.data()) + place;
                      ++count;
                  }
                  return true;
              });
    return count == 1 ? found : std::nullopt;
}

}  // namespace

std::optional<std::size_t> findShadowMatrix(const Program &program) {
    return onlyPlaceOf(program, kShadowMatrix);
}

std::optional<std::size_t> findMirrorCamera(const Program &program) {
    return onlyPlaceOf(program, kMirrorCamera);
}

std::optional<MirrorDrawPlaces> findMirrorDraws(const Program &program) {
    const std::optional<std::size_t> draw = onlyPlaceOf(program, kMirrorDraw);
    const std::optional<std::size_t> select = onlyPlaceOf(program, kPartsSelection);
    if (!draw || !select || !matches(program.bytes, *draw + kMirrorLoopAt, kMirrorLoop)) {
        return std::nullopt;
    }
    return MirrorDrawPlaces{.draw = *draw, .select = *select};
}

std::optional<PlayScreenPlaces> findActionWheel(const Program &program) {
    std::optional<PlayScreenPlaces> found;
    int count = 0;
    eachPlace(program, std::byte{kWheelNamed[0]}, kWheelNamed.size(),
              [&](std::span<const std::byte> code, std::size_t place) {
                  if (!matches(code, place, kWheelNamed)) {
                      return true;
                  }
                  const std::size_t start = static_cast<std::size_t>(code.data() - program.bytes.data()) + place;
                  // A text's distance is from the end of its 4 bytes, and counts both ways: the 32 bits wrap.
                  const auto textAt = [&](std::size_t distanceAt) {
                      const auto end = static_cast<std::uint32_t>(start + distanceAt + sizeof(std::uint32_t));
                      const std::uint32_t target = end + number(code, place + distanceAt);
                      return std::size_t{target};
                  };
                  if (textIsAt(program, textAt(kWheelPlayAt), kPlayText) &&
                      textIsAt(program, textAt(kWheelTextAt), kWheelText)) {
                      ++count;
                      found = PlayScreenPlaces{.code = start, .wheel = number(code, place + kWheelAt)};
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
