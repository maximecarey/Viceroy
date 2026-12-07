#include "strategies/AudioViewer.h"
#include <colonize/Coldig.h>
#include <colonize/SoundId.h>
#include <iostream>
#include <stdexcept>

void AudioViewer::view(const std::string& binFilePath, ViewerContext& ctx) {
    Colonize::Coldig coldig;
    if (!coldig.load(binFilePath)) {
        throw std::runtime_error("Failed to load digital audio file: " + binFilePath);
    }

    if (coldig.soundCount() == 0) {
        throw std::runtime_error("No sound effects found in " + binFilePath);
    }

    size_t currentIdx = 0;
    bool autoPlay = false;
    bool isPlaying = false;
    std::string statusMsg = "";
    Uint32 statusMsgTime = 0;

    SDL_AudioDeviceID audioDevice = 0;
    uint32_t activeDeviceRate = 0;

    auto stopSound = [&]() {
        if (audioDevice) {
            SDL_ClearQueuedAudio(audioDevice);
            SDL_PauseAudioDevice(audioDevice, 1);
        }
        isPlaying = false;
    };

    auto playCurrentSound = [&]() {
        if (currentIdx >= coldig.soundCount()) return;
        const auto& sfx = coldig.getSound(currentIdx);

        if (!audioDevice || activeDeviceRate != sfx.sampleRate) {
            if (audioDevice) {
                SDL_CloseAudioDevice(audioDevice);
                audioDevice = 0;
            }
            SDL_AudioSpec want, have;
            SDL_zero(want);
            want.freq = static_cast<int>(sfx.sampleRate);
            want.format = AUDIO_U8;
            want.channels = 1;
            want.samples = 1024;
            audioDevice = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
            if (!audioDevice) {
                std::cerr << "Warning: SDL_OpenAudioDevice failed: " << SDL_GetError() << "\n";
                return;
            }
            activeDeviceRate = sfx.sampleRate;
        }

        SDL_ClearQueuedAudio(audioDevice);
        SDL_QueueAudio(audioDevice, sfx.pcmData.data(), static_cast<Uint32>(sfx.pcmData.size()));
        SDL_PauseAudioDevice(audioDevice, 0);
        isPlaying = true;
    };

    bool running = true;
    SDL_Event event;

    // Start playing the first sound automatically
    playCurrentSound();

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
                        if (isPlaying) {
                            stopSound();
                            autoPlay = false;
                        } else {
                            playCurrentSound();
                        }
                        break;
                    case SDLK_RIGHT:
                    case SDLK_DOWN:
                    case SDLK_PAGEDOWN:
                        currentIdx = (currentIdx + 1) % coldig.soundCount();
                        playCurrentSound();
                        break;
                    case SDLK_LEFT:
                    case SDLK_UP:
                    case SDLK_PAGEUP:
                        currentIdx = (currentIdx == 0 ? coldig.soundCount() - 1 : currentIdx - 1);
                        playCurrentSound();
                        break;
                    case SDLK_HOME:
                        currentIdx = 0;
                        playCurrentSound();
                        break;
                    case SDLK_END:
                        currentIdx = coldig.soundCount() - 1;
                        playCurrentSound();
                        break;
                    case SDLK_a:
                        autoPlay = !autoPlay;
                        if (autoPlay) {
                            statusMsg = "Auto-play enabled";
                            statusMsgTime = SDL_GetTicks();
                            if (!isPlaying) {
                                playCurrentSound();
                            }
                        } else {
                            statusMsg = "Auto-play disabled";
                            statusMsgTime = SDL_GetTicks();
                        }
                        break;
                    case SDLK_e: {
                        const auto& sfx = coldig.getSound(currentIdx);
                        char fname[64];
                        snprintf(fname, sizeof(fname), "sound_%02zu_%s.wav", currentIdx, Colonize::getSoundName(sfx.id));
                        if (coldig.exportWav(currentIdx, fname)) {
                            statusMsg = std::string("Exported ") + fname;
                        } else {
                            statusMsg = "Failed to export WAV";
                        }
                        statusMsgTime = SDL_GetTicks();
                        break;
                    }
                    default:
                        break;
                }
            }
        }

        // Check if audio has finished playing
        if (audioDevice) {
            Uint32 queued = SDL_GetQueuedAudioSize(audioDevice);
            if (queued == 0 && isPlaying) {
                isPlaying = false;
                if (autoPlay) {
                    if (currentIdx + 1 < coldig.soundCount()) {
                        currentIdx++;
                        playCurrentSound();
                    } else {
                        autoPlay = false;
                        statusMsg = "Finished playing all sounds";
                        statusMsgTime = SDL_GetTicks();
                    }
                }
            }
        }

        // Render UI
        int windowWidth = 800, windowHeight = 600;
        SDL_GetWindowSize(window, &windowWidth, &windowHeight);

        // Dark background from palette
        const SDL_Color bgColor = ctx.getPaletteColor(45);
        const SDL_Color cardColor = ctx.getPaletteColor(44);
        const SDL_Color borderColor = ctx.getPaletteColor(39);
        const SDL_Color canvasColor = ctx.getPaletteColor(46);
        const SDL_Color midLineColor = ctx.getPaletteColor(40);
        const SDL_Color waveColor = ctx.getPaletteColor(10);

        SDL_SetRenderDrawColor(renderer, bgColor.r, bgColor.g, bgColor.b, bgColor.a);
        SDL_RenderClear(renderer);

        const auto& sfx = coldig.getSound(currentIdx);

        // Header Panel (Card)
        SDL_Rect headerCard = { 20, 20, windowWidth - 40, 110 };
        SDL_SetRenderDrawColor(renderer, cardColor.r, cardColor.g, cardColor.b, cardColor.a);
        SDL_RenderFillRect(renderer, &headerCard);
        SDL_SetRenderDrawColor(renderer, borderColor.r, borderColor.g, borderColor.b, borderColor.a);
        SDL_RenderDrawRect(renderer, &headerCard);

        // Title and index
        char indexBuf[64];
        snprintf(indexBuf, sizeof(indexBuf), "Sound %02zu / %02zu: %s", 
                 currentIdx + 1, coldig.soundCount(), Colonize::getSoundName(sfx.id));
        ctx.renderText(indexBuf, 35, 32, false, 2);

        // Description
        ctx.renderText(Colonize::getSoundDescription(sfx.id), 35, 58, false, 1);

        // Audio technical stats
        char statsBuf[128];
        snprintf(statsBuf, sizeof(statsBuf), "Offset: 0x%05X (%u B) | Len: %u B | Rate: %u Hz | Dur: %.2fs",
                 sfx.offset, sfx.offset, sfx.length, sfx.sampleRate, sfx.duration);
        ctx.renderText(statsBuf, 35, 78, false, 1);

        // Status badge
        char statusBuf[64];
        snprintf(statusBuf, sizeof(statusBuf), "[%s]  Auto-Play: [%s]",
                 isPlaying ? "PLAYING" : "STOPPED",
                 autoPlay ? "ON" : "OFF");
        ctx.renderText(statusBuf, 35, 98, false, 1);

        // Waveform Box
        int waveX = 20;
        int waveY = 145;
        int waveW = windowWidth - 40;
        int waveH = windowHeight - 230;
        if (waveH < 100) waveH = 100;

        SDL_Rect waveCard = { waveX, waveY, waveW, waveH };
        SDL_SetRenderDrawColor(renderer, canvasColor.r, canvasColor.g, canvasColor.b, canvasColor.a);
        SDL_RenderFillRect(renderer, &waveCard);
        SDL_SetRenderDrawColor(renderer, borderColor.r, borderColor.g, borderColor.b, borderColor.a);
        SDL_RenderDrawRect(renderer, &waveCard);

        // Center line
        int centerY = waveY + waveH / 2;
        SDL_SetRenderDrawColor(renderer, midLineColor.r, midLineColor.g, midLineColor.b, midLineColor.a);
        SDL_RenderDrawLine(renderer, waveX, centerY, waveX + waveW, centerY);

        // Draw waveform
        if (!sfx.pcmData.empty() && waveW > 0) {
            size_t sampleCount = sfx.pcmData.size();
            double samplesPerPixel = static_cast<double>(sampleCount) / waveW;
            int halfH = waveH / 2 - 4;

            SDL_SetRenderDrawColor(renderer, waveColor.r, waveColor.g, waveColor.b, waveColor.a); // Oscilloscope line
            for (int x = 0; x < waveW; ++x) {
                size_t startSample = static_cast<size_t>(x * samplesPerPixel);
                size_t endSample = static_cast<size_t>((x + 1) * samplesPerPixel);
                if (endSample > sampleCount) endSample = sampleCount;
                if (startSample >= endSample) startSample = endSample > 0 ? endSample - 1 : 0;

                uint8_t minVal = 255;
                uint8_t maxVal = 0;
                for (size_t s = startSample; s < endSample; ++s) {
                    uint8_t val = sfx.pcmData[s];
                    if (val < minVal) minVal = val;
                    if (val > maxVal) maxVal = val;
                }

                // Convert 8-bit unsigned (0..255, center 128) to pixel Y
                int yMin = centerY - static_cast<int>((static_cast<int>(maxVal) - 128) * halfH / 128.0);
                int yMax = centerY - static_cast<int>((static_cast<int>(minVal) - 128) * halfH / 128.0);
                if (yMin > yMax) std::swap(yMin, yMax);
                if (yMin == yMax) {
                    yMin = std::max(waveY + 2, yMin - 1);
                    yMax = std::min(waveY + waveH - 2, yMax + 1);
                }

                SDL_RenderDrawLine(renderer, waveX + x, yMin, waveX + x, yMax);
            }
        }

        // Bottom Controls Bar
        int footerY = windowHeight - 70;
        ctx.renderText("[Space] Play/Stop    [< / >] Prev/Next Sound    [A] Toggle Auto-Play", 25, footerY, false, 1);
        ctx.renderText("[E] Export Current WAV    [Home/End] First/Last    [Q / Esc] Quit", 25, footerY + 18, false, 1);

        // Flash message if any
        if (!statusMsg.empty() && SDL_GetTicks() - statusMsgTime < 3000) {
            ctx.renderText(statusMsg, windowWidth - 25, footerY + 9, true, 1);
        }

        SDL_RenderPresent(renderer);
        SDL_Delay(16); // ~60 fps
    }

    stopSound();
    if (audioDevice) {
        SDL_CloseAudioDevice(audioDevice);
    }
}

