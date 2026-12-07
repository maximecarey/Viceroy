#include "strategies/SoundtrackViewer.h"
#include <colonize/Gsound.h>
#include <colonize/MusicId.h>
#include <managers/SoundManager.h>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>

static constexpr uint8_t VOICE_PALETTE_INDICES[] = {
    11,  // Cyan / Bright Cyan
    10,  // Emerald / Bright Green
    14,  // Amber / Yellow
    13,  // Orange
    12,  // Coral / Red
    9,   // Sky Blue
    80,  // Gold Emphasis
    146  // Bright Yellow
};
static constexpr size_t NUM_VOICE_COLORS = sizeof(VOICE_PALETTE_INDICES) / sizeof(VOICE_PALETTE_INDICES[0]);

void SoundtrackViewer::view(const std::string& colFilePath, ViewerContext& ctx) {
    Colonize::Gsound gsound;
    if (!gsound.load(colFilePath)) {
        throw std::runtime_error("Failed to load soundtrack file: " + colFilePath);
    }

    if (gsound.getTrackCount() == 0) {
        throw std::runtime_error("No soundtrack tracks found in " + colFilePath);
    }

    Viceroy::SoundManager soundManager;
    if (!soundManager.initialize()) {
        std::cerr << "Warning: SoundManager failed to initialize audio device\n";
    }
    soundManager.loadGsound(colFilePath);

    float volume = 0.8f;
    soundManager.setMasterVolume(volume);
    soundManager.setMusicVolume(volume);

    size_t currentIdx = 0;
    bool loopTrack = true;
    bool autoPlay = false;
    bool wasPlaying = false;
    std::string statusMsg = "";
    Uint32 statusMsgTime = 0;

    Colonize::TrackVisualInfo currentVisualInfo;
    size_t currentMidiSize = 0;

    auto updateCurrentTrackInfo = [&]() {
        if (currentIdx >= gsound.getTrackCount()) return;
        const auto& track = gsound.getTracks()[currentIdx];
        currentVisualInfo = gsound.getTrackVisualInfo(track.id);
        auto midiData = gsound.createStandardMidi(track.id);
        currentMidiSize = midiData.size();
    };

    auto playCurrentTrack = [&]() {
        if (currentIdx >= gsound.getTrackCount()) return;
        const auto& track = gsound.getTracks()[currentIdx];
        updateCurrentTrackInfo();
        soundManager.playMusic(track.id, loopTrack && !autoPlay);
        wasPlaying = true;
    };

    // Load initial track info and start playback
    updateCurrentTrackInfo();
    playCurrentTrack();

    bool running = true;
    SDL_Event event;
    SDL_Window* window = ctx.getWindow();
    SDL_Renderer* renderer = ctx.getRenderer();

    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = false;
            } else if (event.type == SDL_KEYDOWN) {
                switch (event.key.keysym.sym) {
                    case SDLK_ESCAPE:
                    case SDLK_q:
                        running = false;
                        break;

                    case SDLK_SPACE:
                        if (soundManager.isMusicPlaying()) {
                            if (soundManager.isMusicPaused()) {
                                soundManager.resumeMusic();
                            } else {
                                soundManager.pauseMusic();
                            }
                        } else {
                            playCurrentTrack();
                        }
                        break;

                    case SDLK_RIGHT:
                    case SDLK_DOWN:
                    case SDLK_PAGEDOWN:
                        currentIdx = (currentIdx + 1) % gsound.getTrackCount();
                        playCurrentTrack();
                        break;

                    case SDLK_LEFT:
                    case SDLK_UP:
                    case SDLK_PAGEUP:
                        currentIdx = (currentIdx == 0 ? gsound.getTrackCount() - 1 : currentIdx - 1);
                        playCurrentTrack();
                        break;

                    case SDLK_HOME:
                        currentIdx = 0;
                        playCurrentTrack();
                        break;

                    case SDLK_END:
                        currentIdx = gsound.getTrackCount() - 1;
                        playCurrentTrack();
                        break;

                    case SDLK_l:
                        loopTrack = !loopTrack;
                        if (loopTrack) {
                            autoPlay = false;
                        }
                        statusMsg = loopTrack ? "Track Looping: ON" : "Track Looping: OFF";
                        statusMsgTime = SDL_GetTicks();
                        if (soundManager.isMusicPlaying()) {
                            playCurrentTrack();
                        }
                        break;

                    case SDLK_a:
                        autoPlay = !autoPlay;
                        if (autoPlay) {
                            loopTrack = false;
                            statusMsg = "Auto-play enabled";
                            statusMsgTime = SDL_GetTicks();
                            if (!soundManager.isMusicPlaying()) {
                                playCurrentTrack();
                            }
                        } else {
                            statusMsg = "Auto-play disabled";
                            statusMsgTime = SDL_GetTicks();
                        }
                        break;

                    case SDLK_e: {
                        const auto& track = gsound.getTracks()[currentIdx];
                        char fname[128];
                        snprintf(fname, sizeof(fname), "track_%02zu_%s.mid", currentIdx + 1, track.name.c_str());
                        if (gsound.exportMidi(track.id, fname)) {
                            statusMsg = std::string("Exported ") + fname;
                        } else {
                            statusMsg = "Failed to export MIDI";
                        }
                        statusMsgTime = SDL_GetTicks();
                        break;
                    }

                    case SDLK_m:
                        soundManager.setMusicMuted(!soundManager.isMusicMuted());
                        statusMsg = soundManager.isMusicMuted() ? "Muted" : "Unmuted";
                        statusMsgTime = SDL_GetTicks();
                        break;

                    case SDLK_EQUALS:
                    case SDLK_PLUS:
                    case SDLK_KP_PLUS:
                        volume = std::min(1.0f, volume + 0.1f);
                        soundManager.setMasterVolume(volume);
                        soundManager.setMusicVolume(volume);
                        {
                            char vBuf[32];
                            snprintf(vBuf, sizeof(vBuf), "Volume: %d%%", static_cast<int>(volume * 100));
                            statusMsg = vBuf;
                        }
                        statusMsgTime = SDL_GetTicks();
                        break;

                    case SDLK_MINUS:
                    case SDLK_UNDERSCORE:
                    case SDLK_KP_MINUS:
                        volume = std::max(0.0f, volume - 0.1f);
                        soundManager.setMasterVolume(volume);
                        soundManager.setMusicVolume(volume);
                        {
                            char vBuf[32];
                            snprintf(vBuf, sizeof(vBuf), "Volume: %d%%", static_cast<int>(volume * 100));
                            statusMsg = vBuf;
                        }
                        statusMsgTime = SDL_GetTicks();
                        break;

                    default:
                        break;
                }
            }
        }

        // Auto-play / Advance logic
        bool isPlaying = soundManager.isMusicPlaying();
        if (wasPlaying && !isPlaying && !soundManager.isMusicPaused()) {
            wasPlaying = false;
            if (autoPlay) {
                if (currentIdx + 1 < gsound.getTrackCount()) {
                    currentIdx++;
                    playCurrentTrack();
                } else {
                    autoPlay = false;
                    statusMsg = "Finished playing all tracks";
                    statusMsgTime = SDL_GetTicks();
                }
            }
        } else if (isPlaying) {
            wasPlaying = true;
        }

        // Window & Layout
        int windowWidth = 800, windowHeight = 600;
        SDL_GetWindowSize(window, &windowWidth, &windowHeight);

        // Palette-driven viewer UI colors
        const SDL_Color bgColor = ctx.getPaletteColor(45);
        const SDL_Color cardColor = ctx.getPaletteColor(44);
        const SDL_Color borderColor = ctx.getPaletteColor(39);
        const SDL_Color canvasColor = ctx.getPaletteColor(46);
        const SDL_Color separatorColor = ctx.getPaletteColor(42);
        const SDL_Color ledOffColor = ctx.getPaletteColor(40);
        const SDL_Color gridColor = ctx.getPaletteColor(43);
        const SDL_Color activeNoteColor = ctx.getPaletteColor(15);
        const SDL_Color playheadColor = ctx.getPaletteColor(146);

        // Dark background
        SDL_SetRenderDrawColor(renderer, bgColor.r, bgColor.g, bgColor.b, bgColor.a);
        SDL_RenderClear(renderer);

        const auto& track = gsound.getTracks()[currentIdx];

        // 1. Header Card
        SDL_Rect headerCard = { 20, 20, windowWidth - 40, 110 };
        SDL_SetRenderDrawColor(renderer, cardColor.r, cardColor.g, cardColor.b, cardColor.a);
        SDL_RenderFillRect(renderer, &headerCard);
        SDL_SetRenderDrawColor(renderer, borderColor.r, borderColor.g, borderColor.b, borderColor.a);
        SDL_RenderDrawRect(renderer, &headerCard);

        // Title and index
        char titleBuf[128];
        uint16_t rawId = static_cast<uint16_t>(track.id);
        if (rawId > 0xff) {
            snprintf(titleBuf, sizeof(titleBuf), "Track %02zu / %02zu: %s (ID: 0x%04X)",
                     currentIdx + 1, gsound.getTrackCount(), track.name.c_str(), rawId);
        } else {
            snprintf(titleBuf, sizeof(titleBuf), "Track %02zu / %02zu: %s (ID: 0x%02X)",
                     currentIdx + 1, gsound.getTrackCount(), track.name.c_str(), rawId);
        }
        ctx.renderText(titleBuf, 35, 32, false, 2);

        // Category & Description
        std::string desc = std::string("Category: ") +
                           (track.category == Colonize::MusicCategory::General ? "General" :
                            track.category == Colonize::MusicCategory::Independence ? "Independence" :
                            track.category == Colonize::MusicCategory::Military ? "Military" :
                            track.category == Colonize::MusicCategory::Indian ? "Indian" :
                            track.category == Colonize::MusicCategory::Cutscene ? "Cutscene" :
                            track.category == Colonize::MusicCategory::Anthem ? "Anthem" : "None") +
                           "  |  " + std::string(Colonize::getMusicDescription(track.id));
        ctx.renderText(desc, 35, 58, false, 1);

        // Technical Stats
        char statsBuf[160];
        snprintf(statsBuf, sizeof(statsBuf), "Voices: %zu | Tempo: %u BPM | Total Ticks: %u | SMF: %zu B",
                 track.voiceOffsets.size(), currentVisualInfo.tempoBpm, currentVisualInfo.totalTicks, currentMidiSize);
        ctx.renderText(statsBuf, 35, 78, false, 1);

        // Status badge
        char statusBuf[128];
        const char* playState = soundManager.isMusicPlaying() ?
            (soundManager.isMusicPaused() ? "PAUSED" : "PLAYING") : "STOPPED";
        snprintf(statusBuf, sizeof(statusBuf), "[%s]  Loop: [%s]  Auto-Play: [%s]  Vol: %d%%",
                 playState,
                 loopTrack ? "ON" : "OFF",
                 autoPlay ? "ON" : "OFF",
                 static_cast<int>(volume * 100));
        ctx.renderText(statusBuf, 35, 98, false, 1);

        // 2. Main Visual Card (Piano Roll & Voice Lanes)
        int cardX = 20;
        int cardY = 145;
        int cardW = windowWidth - 40;
        int cardH = windowHeight - 230;
        if (cardH < 120) cardH = 120;

        SDL_Rect visualCard = { cardX, cardY, cardW, cardH };
        SDL_SetRenderDrawColor(renderer, canvasColor.r, canvasColor.g, canvasColor.b, canvasColor.a);
        SDL_RenderFillRect(renderer, &visualCard);
        SDL_SetRenderDrawColor(renderer, borderColor.r, borderColor.g, borderColor.b, borderColor.a);
        SDL_RenderDrawRect(renderer, &visualCard);

        uint32_t currentTicks = soundManager.getMusicPositionTicks();
        uint32_t totalTicks = std::max<uint32_t>(currentVisualInfo.totalTicks, 1);
        if (loopTrack && totalTicks > 0) {
            currentTicks = currentTicks % totalTicks;
        }

        size_t numVoices = std::max<size_t>(track.voiceOffsets.size(), 1);
        int laneSidebarW = 60;
        int gridX = cardX + laneSidebarW;
        int gridW = cardW - laneSidebarW - 10;
        int laneH = cardH / static_cast<int>(numVoices);

        // Draw Voice Lanes
        for (size_t v = 0; v < numVoices; ++v) {
            int laneY = cardY + static_cast<int>(v) * laneH;
            SDL_Color vColor = ctx.getPaletteColor(VOICE_PALETTE_INDICES[v % NUM_VOICE_COLORS]);

            // Lane separator line
            if (v > 0) {
                SDL_SetRenderDrawColor(renderer, separatorColor.r, separatorColor.g, separatorColor.b, separatorColor.a);
                SDL_RenderDrawLine(renderer, cardX, laneY, cardX + cardW, laneY);
            }

            // Check if this voice currently has an active sounding note
            bool voiceActive = false;
            for (const auto& note : currentVisualInfo.notes) {
                if (note.voiceIndex == v && currentTicks >= note.startTick && currentTicks <= note.startTick + note.duration) {
                    voiceActive = true;
                    break;
                }
            }

            // Voice Channel Label
            char laneLbl[16];
            snprintf(laneLbl, sizeof(laneLbl), "V%zu", v + 1);
            ctx.renderText(laneLbl, cardX + 8, laneY + laneH / 2 - 6, false, 1);

            // Active LED indicator
            SDL_Rect ledRect = { cardX + 38, laneY + laneH / 2 - 4, 8, 8 };
            if (voiceActive && soundManager.isMusicPlaying() && !soundManager.isMusicPaused()) {
                SDL_SetRenderDrawColor(renderer, vColor.r, vColor.g, vColor.b, 255);
            } else {
                SDL_SetRenderDrawColor(renderer, ledOffColor.r, ledOffColor.g, ledOffColor.b, ledOffColor.a);
            }
            SDL_RenderFillRect(renderer, &ledRect);
        }

        // Draw Beat markers / measure grid
        uint32_t measureTicks = 288; // 4 quarter notes
        if (totalTicks > 0 && gridW > 0) {
            SDL_SetRenderDrawColor(renderer, gridColor.r, gridColor.g, gridColor.b, gridColor.a);
            for (uint32_t t = measureTicks; t < totalTicks; t += measureTicks) {
                int lineX = gridX + static_cast<int>((static_cast<double>(t) / totalTicks) * gridW);
                SDL_RenderDrawLine(renderer, lineX, cardY, lineX, cardY + cardH);
            }
        }

        // Draw Note Rectangles
        if (totalTicks > 0 && gridW > 0) {
            for (const auto& note : currentVisualInfo.notes) {
                if (note.voiceIndex >= numVoices) continue;
                int laneY = cardY + static_cast<int>(note.voiceIndex) * laneH;
                SDL_Color vColor = ctx.getPaletteColor(VOICE_PALETTE_INDICES[note.voiceIndex % NUM_VOICE_COLORS]);

                int noteX = gridX + static_cast<int>((static_cast<double>(note.startTick) / totalTicks) * gridW);
                int noteW = std::max(2, static_cast<int>((static_cast<double>(note.duration) / totalTicks) * gridW));

                // Vertical positioning within voice lane based on pitch (offset relative to standard C3..B5 = 48..84)
                int innerH = std::max(4, laneH - 6);
                int pitchClamped = std::clamp<int>(note.pitch, 36, 96);
                int pitchYOffset = static_cast<int>((96 - pitchClamped) * (innerH - 4) / 60.0);
                int noteY = laneY + 3 + pitchYOffset;
                int noteH = 4;

                // Active note highlight
                bool isNoteSounding = (currentTicks >= note.startTick && currentTicks <= note.startTick + note.duration);
                if (isNoteSounding && soundManager.isMusicPlaying() && !soundManager.isMusicPaused()) {
                    SDL_SetRenderDrawColor(renderer, activeNoteColor.r, activeNoteColor.g, activeNoteColor.b, activeNoteColor.a);
                } else {
                    SDL_SetRenderDrawColor(renderer, vColor.r, vColor.g, vColor.b, 210);
                }

                SDL_Rect noteRect = { noteX, noteY, noteW, noteH };
                SDL_RenderFillRect(renderer, &noteRect);
            }

            // Draw Playhead cursor
            int playheadX = gridX + static_cast<int>((static_cast<double>(currentTicks) / totalTicks) * gridW);
            if (playheadX >= gridX && playheadX <= gridX + gridW) {
                // Golden playhead bar
                SDL_SetRenderDrawColor(renderer, playheadColor.r, playheadColor.g, playheadColor.b, playheadColor.a);
                SDL_RenderDrawLine(renderer, playheadX, cardY, playheadX, cardY + cardH);

                // Small triangular pointer badge at top of playhead
                SDL_Point tri[4] = {
                    { playheadX - 4, cardY },
                    { playheadX + 4, cardY },
                    { playheadX, cardY + 7 },
                    { playheadX - 4, cardY }
                };
                SDL_RenderDrawLines(renderer, tri, 4);
            }
        }

        // 3. Bottom Controls Bar
        int footerY = windowHeight - 70;
        ctx.renderText("[Space] Play/Pause    [< / >] Prev/Next Track    [L] Loop Track    [A] Auto-Play", 25, footerY, false, 1);
        ctx.renderText("[E] Export MIDI    [M] Mute    [+ / -] Volume    [Home/End] First/Last    [Q / Esc] Quit", 25, footerY + 18, false, 1);

        // Flash message if any
        if (!statusMsg.empty() && SDL_GetTicks() - statusMsgTime < 3000) {
            ctx.renderText(statusMsg, windowWidth - 25, footerY + 9, true, 1);
        }

        SDL_RenderPresent(renderer);
        SDL_Delay(16); // ~60 fps
    }

    soundManager.stopMusic();
    soundManager.shutdown();
}

