#include "DialogRenderer.h"
#include "AssetManager.h"
#include "EntityRenderer.h"
#include "RenderedTextTexture.h"
#include "colonize/GameData.h"
#include <algorithm>
#include <cassert>

namespace Viceroy {

namespace {
constexpr int INPUT_FIELD_BORDER = 1;
constexpr int INPUT_FIELD_PADDING = 2;
constexpr int INPUT_FIELD_TOP_PADDING_EXTRA = 1;
constexpr int COMPACT_INPUT_LABEL_SPACING = 2;

bool sameColor(SDL_Color lhs, SDL_Color rhs) {
  return lhs.r == rhs.r && lhs.g == rhs.g && lhs.b == rhs.b && lhs.a == rhs.a;
}

SDL_Color
colorFromPaletteIndex(const std::shared_ptr<Colonize::Palette> &palette,
                      uint8_t index) {
  assert(palette && "DialogRenderer palette must be set before rendering");
  const auto c = palette->getColor(index);
  return SDL_Color{c.r, c.g, c.b, 255};
}
} // namespace

DialogRenderer::DialogRenderer(SDL_Renderer *renderer, int screenWidth,
                               int screenHeight)
    : _renderer(renderer) {
  applyViewportSize(screenWidth, screenHeight, 0.0f, 0.0f);
  _hasExplicitViewport = false;
}

DialogRenderer::~DialogRenderer() {
  clearCharCache();
}

void DialogRenderer::clearCharCache() {
  for (auto &[key, charTex] : _charCache) {
    if (charTex.texture) {
      SDL_DestroyTexture(charTex.texture);
    }
  }
  _charCache.clear();
}

void DialogRenderer::setPalette(std::shared_ptr<Colonize::Palette> palette) {
  _palette = std::move(palette);
  updateColorsFromPalette();
}

void DialogRenderer::updateColorsFromPalette() {
  if (!_palette)
    return;
  _colors.background = colorFromPaletteIndex(_palette, PaletteIndex::Black);
  _colors.border = colorFromPaletteIndex(_palette, PaletteIndex::BrownBorder);
  _colors.borderHighlight =
      colorFromPaletteIndex(_palette, PaletteIndex::BrownHighlight);
  _colors.borderShadow =
      colorFromPaletteIndex(_palette, PaletteIndex::BrownSelection);
  _colors.text = colorFromPaletteIndex(_palette, PaletteIndex::TextGreen);
  _colors.textDisabled =
      colorFromPaletteIndex(_palette, PaletteIndex::TextDisabled);
  _colors.textHighlight =
      colorFromPaletteIndex(_palette, PaletteIndex::BrownHighlight);
  _colors.emphasis =
      colorFromPaletteIndex(_palette, PaletteIndex::GoldEmphasis);
  _colors.emphasisHighlight =
      colorFromPaletteIndex(_palette, PaletteIndex::BrownHighlight);
  _colors.hotkey = colorFromPaletteIndex(_palette, PaletteIndex::GoldEmphasis);
  _colors.hotkeyHighlight =
      colorFromPaletteIndex(_palette, PaletteIndex::BrownHighlight);
  _colors.fontShadow = colorFromPaletteIndex(_palette, PaletteIndex::Black);
  _colors.selected =
      colorFromPaletteIndex(_palette, PaletteIndex::BrownSelection);
  _colors.selectedText = colorFromPaletteIndex(_palette, PaletteIndex::White);
  _colors.checkbox = _colors.emphasis;
  _colors.checkboxFill = _colors.emphasis;
  clearCharCache();
}

void DialogRenderer::setFontManager(std::shared_ptr<FontManager> fontManager) {
  _fontManager = std::move(fontManager);
  updateColorsFromPalette();
}

void DialogRenderer::setAssetManager(AssetManager *assetManager) {
  _assetManager = assetManager;
}

void DialogRenderer::setScreenSize(int width, int height) {
  setViewportSize(width, height, _uiScaleOverride, _uiScaleYOverride);
}

void DialogRenderer::setViewportSize(int width, int height, float uiScale) {
  setViewportSize(width, height, uiScale, uiScale);
}

void DialogRenderer::setViewportSize(int width, int height, float scaleX, float scaleY) {
  if (width <= 0 || height <= 0) {
    return;
  }
  _hasExplicitViewport = true;
  applyViewportSize(width, height, scaleX, scaleY);
}

void DialogRenderer::applyViewportSize(int width, int height, float scaleX, float scaleY) {
  if (width <= 0 || height <= 0) {
    return;
  }
  const float clampedOverrideX = (scaleX > 0.0f) ? scaleX : 0.0f;
  const float clampedOverrideY = (scaleY > 0.0f) ? scaleY : clampedOverrideX;
  const float fitScale = std::max(
      0.5f, std::min(static_cast<float>(width) / ORIGINAL_WIDTH,
                     static_cast<float>(height) / ORIGINAL_HEIGHT));
  const float resolvedScaleX = (clampedOverrideX > 0.0f)
      ? std::clamp(clampedOverrideX, 1.0f, std::max(1.0f, static_cast<float>(width) / ORIGINAL_WIDTH))
      : fitScale;
  const float resolvedScaleY = (clampedOverrideY > 0.0f)
      ? std::clamp(clampedOverrideY, 1.0f, std::max(1.0f, static_cast<float>(height) / ORIGINAL_HEIGHT))
      : resolvedScaleX;

  if (width == _screenWidth && height == _screenHeight &&
      std::abs(_uiScaleOverride - clampedOverrideX) < 0.001f &&
      std::abs(_uiScaleYOverride - clampedOverrideY) < 0.001f &&
      std::abs(_scaleX - resolvedScaleX) < 0.001f &&
      std::abs(_scaleY - resolvedScaleY) < 0.001f) {
    return;
  }

  _screenWidth = width;
  _screenHeight = height;
  _uiScaleOverride = clampedOverrideX;
  _uiScaleYOverride = clampedOverrideY;
  _scaleX = resolvedScaleX;
  _scaleY = resolvedScaleY;
  // Clear character cache since font scale may change
  clearCharCache();
}

void DialogRenderer::updateScreenDimensions() const {
  if (_hasExplicitViewport) {
    return;
  }
  if (_renderer) {
    int w = _screenWidth;
    int h = _screenHeight;
    SDL_Rect vp{0, 0, 0, 0};
    SDL_RenderGetViewport(_renderer, &vp);
    if (vp.w > 0 && vp.h > 0) {
      w = vp.w;
      h = vp.h;
    } else {
      SDL_GetRendererOutputSize(_renderer, &w, &h);
    }
    if (w > 0 && h > 0 && (w != _screenWidth || h != _screenHeight)) {
      const_cast<DialogRenderer *>(this)->applyViewportSize(w, h, _uiScaleOverride, _uiScaleYOverride);
    }
  }
}

DialogRenderer::SidebarMetrics
DialogRenderer::calculateSidebarMetrics(const Dialog &dialog) const {
  SidebarMetrics metrics;
  const auto &icons = dialog.getSidebarIcons();
  if (icons.empty() || !_assetManager) {
    return metrics;
  }

  auto sheet = _assetManager->loadSpriteSheet("ICONS.SS");
  if (!sheet || sheet->getSpriteCount() == 0) {
    return metrics;
  }

  int count = 0;
  for (int spriteIdx : icons) {
    if (spriteIdx < 0 ||
        static_cast<size_t>(spriteIdx) >= sheet->getSpriteCount()) {
      continue;
    }
    int sw = sheet->sprites[spriteIdx].width;
    int sh = sheet->sprites[spriteIdx].height;
    if (sw <= 0 || sh <= 0) {
      continue;
    }
    if (sw > metrics.maxIconWidth) {
      metrics.maxIconWidth = sw;
    }
    if (count > 0) {
      metrics.iconColHeight += SIDEBAR_ICON_SPACING;
    }
    metrics.iconColHeight += sh;
    count++;
  }

  if (count > 0) {
    metrics.hasIcons = true;
    metrics.iconColShift = metrics.maxIconWidth + SIDEBAR_ICON_GAP;
  }
  return metrics;
}

DialogRenderer::DialogLayout
DialogRenderer::calculateDialogLayout(const Dialog &dialog,
                                      const Colonize::Font &font) const {
  updateScreenDimensions();
  DialogLayout layout;

  SidebarMetrics sidebar = calculateSidebarMetrics(dialog);

  const auto renderableOptions = getRenderableOptions(dialog);
  layout.contentOrigWidth = dialog.getWidth().value_or(DEFAULT_WIDTH);
  int maxOptionWidth = 0;
  for (const auto &option : renderableOptions) {
    if (!option.text.empty() &&
        (!option.isInputField || option.isTypedInputControl())) {
      int optW = calculateTextWidth(option.text, font);
      if (option.unitIcon.has_value()) {
        optW += 20;
      } else if (option.isTypedInputControl()) {
        optW += MENU_TEXT_INDENT + 10 + 96 + (option.isBrowseableInput() ? 18 : 0);
      } else if (option.isDropdown()) {
        int maxChoiceW = calculateTextWidth("---", font);
        for (const auto &choice : option.choices) {
          maxChoiceW = std::max(maxChoiceW, calculateTextWidth(choice, font));
        }
        const int dropdownNativeW = std::clamp(maxChoiceW + 16, 52, 115);
        optW += MENU_TEXT_INDENT + 10 + dropdownNativeW;
      } else if (option.isCheckboxControl(dialog.isCheckbox())) {
        optW += CHECKBOX_INDENT + CHECKBOX_SIZE + CHECKBOX_MARGIN;
      } else {
        optW += MENU_TEXT_INDENT;
      }
      if (!option.rightText.empty()) {
        optW += calculateTextWidth(option.rightText, font) + 8;
      }
      maxOptionWidth = std::max(maxOptionWidth, optW);
    }
  }
  const int maxAllowedContentWidth =
      ORIGINAL_WIDTH - 4 - 2 * TEXT_PADDING - sidebar.iconColShift;
  if (maxOptionWidth + TEXT_PADDING > layout.contentOrigWidth &&
      maxAllowedContentWidth > layout.contentOrigWidth) {
    layout.contentOrigWidth =
        std::min(maxAllowedContentWidth, maxOptionWidth + TEXT_PADDING);
  }
  int origWidth =
      layout.contentOrigWidth + 2 * TEXT_PADDING + sidebar.iconColShift;
  int origHeight = calculateDialogHeight(dialog, layout.contentOrigWidth);

  const int totalOptions = static_cast<int>(renderableOptions.size());
  layout.firstVisibleOption = 0;
  layout.visibleOptionCount = totalOptions;
  layout.isOptionListScrollable = false;
  layout.scrollIndicatorOrigHeight = 0;

  if (totalOptions > 0 && _fontManager && _fontManager->isReady()) {
    const int fontHeight = font.getMaxHeight();
    const int optSpacing = dialog.useCompactOptionSpacing() ? 1 : OPTION_SPACING;
    std::vector<int> optOrigHeights;
    optOrigHeights.reserve(renderableOptions.size());
    int allOptsOrigH = 0;
    int maxSingleOptOrigH = fontHeight;
    for (size_t i = 0; i < renderableOptions.size(); ++i) {
      const auto &opt = renderableOptions[i];
      int h = fontHeight;
      if (opt.unitIcon.has_value()) {
        h = std::max(h, 16);
      }
      if (opt.isInputField) {
        h += (INPUT_FIELD_PADDING + INPUT_FIELD_TOP_PADDING_EXTRA) +
             INPUT_FIELD_PADDING;
      }
      optOrigHeights.push_back(h);
      allOptsOrigH += h;
      if (i > 0) {
        allOptsOrigH += optSpacing;
      }
      maxSingleOptOrigH = std::max(maxSingleOptOrigH, h);
    }

    const int maxOrigHeight = std::max(
        80,
        static_cast<int>(static_cast<float>(_screenHeight) /
                         std::max(0.5f, _scaleY)) - 8);
    if (origHeight > maxOrigHeight) {
      constexpr int SCROLL_ARROW_ORIG_H = 6;
      const int nonOptOrigH = std::max(0, origHeight - allOptsOrigH);
      const int availOptsOrigH =
          std::max(maxSingleOptOrigH,
                   maxOrigHeight - nonOptOrigH - 2 * SCROLL_ARROW_ORIG_H);
      const int maxVisibleByUniform = std::clamp(
          (availOptsOrigH + optSpacing) / std::max(1, maxSingleOptOrigH + optSpacing),
          1, totalOptions);
      if (maxVisibleByUniform < totalOptions) {
        layout.isOptionListScrollable = true;
        layout.visibleOptionCount = maxVisibleByUniform;
        layout.scrollIndicatorOrigHeight = SCROLL_ARROW_ORIG_H;
        layout.firstVisibleOption = dialog.resolveVisibleWindow(maxVisibleByUniform);

        int visOptsOrigH = 0;
        const int endIdx = std::min(
            totalOptions, layout.firstVisibleOption + layout.visibleOptionCount);
        for (int idx = layout.firstVisibleOption; idx < endIdx; ++idx) {
          visOptsOrigH += optOrigHeights[idx];
          if (idx > layout.firstVisibleOption) {
            visOptsOrigH += optSpacing;
          }
        }
        origHeight = nonOptOrigH + 2 * SCROLL_ARROW_ORIG_H + visOptsOrigH;
        if (sidebar.hasIcons) {
          origHeight = std::max(origHeight, 2 * TEXT_PADDING + sidebar.iconColHeight);
        }
      } else {
        dialog.resolveVisibleWindow(totalOptions);
      }
    } else {
      dialog.resolveVisibleWindow(totalOptions);
    }
  } else {
    dialog.resolveVisibleWindow(totalOptions);
  }

  layout.dialogWidth = scaleX(origWidth);
  layout.dialogHeight = scaleY(origHeight);

  if (dialog.getX().has_value()) {
    layout.dialogX = scaleX(dialog.getX().value());
  } else {
    layout.dialogX = (_screenWidth - layout.dialogWidth) / 2;
  }

  if (dialog.getY().has_value()) {
    layout.dialogY = scaleY(dialog.getY().value());
    if (layout.isOptionListScrollable &&
        layout.dialogY + layout.dialogHeight > _screenHeight - scaleY(2)) {
      layout.dialogY = std::max(scaleY(2), (_screenHeight - layout.dialogHeight) / 2);
    }
  } else {
    layout.dialogY = (_screenHeight - layout.dialogHeight) / 2;
  }

  int dialogX = dialog.getX().has_value() ? dialog.getX().value()
                                          : (ORIGINAL_WIDTH - origWidth) / 2;
  int dialogY = dialog.getY().has_value() ? dialog.getY().value()
                                          : (ORIGINAL_HEIGHT - origHeight) / 2;

  if (!dialog.getPortraitAsset().empty()) {
    int pw = 149;
    int ph = 95;
    int overlapY = 8;
    int alignment = 1;
    int overlapX = 0;
    if (_assetManager) {
      auto sheet = _assetManager->loadSpriteSheet(dialog.getPortraitAsset());
      if (sheet && sheet->getSpriteCount() > 0) {
        if (sheet->sprites[0].width > 0)
          pw = sheet->sprites[0].width;
        if (sheet->sprites[0].height > 0)
          ph = sheet->sprites[0].height;
        overlapY = sheet->getOverlapY();
        alignment = sheet->getAlignment();
        overlapX = sheet->getOverlapX();
      }
    }

    // Indian chiefs (IND*) and the Crown King (KING.SS, 79x161) stand
    // full-figure on the left side of the screen with the dialog to their right.
    bool isLeftFullFigure =
        (dialog.getPortraitAsset().rfind("IND", 0) == 0) ||
        Dialog::isKingPortraitAsset(dialog.getPortraitAsset()) || (ph > 140);
    if (isLeftFullFigure) {
      // Indian chiefs stand full-figure on the left side of the screen
      // with speech dialog positioned on the right side overlapping behind chief arm
      int portraitX = 10;
      int portraitY = std::max(6, (ORIGINAL_HEIGHT - ph) / 2);
      if (!dialog.getX().has_value()) {
        dialogX = portraitX + pw - 9;
        if (dialogX + origWidth > ORIGINAL_WIDTH - 4) {
          dialogX = ORIGINAL_WIDTH - 4 - origWidth;
        }
      }
      if (!dialog.getY().has_value()) {
        dialogY = (ORIGINAL_HEIGHT - origHeight) / 2;
      }

      const int offsetX = (_screenWidth - scaleX(ORIGINAL_WIDTH)) / 2;
      const int offsetY = (_screenHeight - scaleY(ORIGINAL_HEIGHT)) / 2;
      layout.dialogX = offsetX + scaleX(dialogX);
      layout.dialogY = offsetY + scaleY(dialogY);
      layout.portraitX = offsetX + scaleX(portraitX);
      layout.portraitY = offsetY + scaleY(portraitY);
      layout.portraitWidth = scaleX(pw);
      layout.portraitHeight = scaleY(ph);
      layout.hasPortrait = true;
    } else {
      // Standard advisor dialog: center (portrait + dialog) vertically together
      // when dialogY is not explicitly fixed, overlapping vertically by overlapY
      int portraitY = 0;
      if (dialog.getY().has_value()) {
        portraitY = dialogY - (ph - overlapY);
      } else {
        int totalH = (ph - overlapY) + origHeight;
        portraitY = (ORIGINAL_HEIGHT - totalH) / 2;
        dialogY = portraitY + (ph - overlapY);
      }
      if (portraitY < 2) {
        int shift = 2 - portraitY;
        portraitY += shift;
        dialogY += shift;
      }

      // Position portrait horizontally per MadsPack alignment (0=Left, 1=Center, 2=Right)
      int portraitX = dialogX + (origWidth - pw) / 2;
      if (alignment == 0) {
        portraitX = dialogX - (pw - overlapX);
      } else if (alignment == 2) {
        portraitX = dialogX + origWidth - overlapX;
      }
      if (portraitX < 2) {
        int shift = 2 - portraitX;
        portraitX += shift;
        dialogX += shift;
      } else if (portraitX + pw > ORIGINAL_WIDTH - 2) {
        int shift = (portraitX + pw) - (ORIGINAL_WIDTH - 2);
        portraitX -= shift;
        dialogX -= shift;
      }
      dialogX = std::clamp(
          dialogX, 2, std::max(2, ORIGINAL_WIDTH - 2 - origWidth));

      const int offsetX = (_screenWidth - scaleX(ORIGINAL_WIDTH)) / 2;
      const int offsetY = (_screenHeight - scaleY(ORIGINAL_HEIGHT)) / 2;
      layout.dialogX = offsetX + scaleX(dialogX);
      layout.dialogY = offsetY + scaleY(dialogY);
      layout.portraitX = offsetX + scaleX(portraitX);
      layout.portraitY = offsetY + scaleY(portraitY);
      layout.portraitWidth = scaleX(pw);
      layout.portraitHeight = scaleY(ph);
      layout.hasPortrait = true;
    }
  } else {
    layout.hasPortrait = false;
  }

  int scaledTextPadding = scaleX(TEXT_PADDING);
  int scaledMenuPadding = scaleX(MENU_PADDING);
  int scaledSidebarShift = scaleX(sidebar.iconColShift);

  layout.sidebarOrigWidth = sidebar.iconColShift;
  layout.sidebarIconX =
      sidebar.hasIcons
          ? (layout.dialogX + scaleX(BORDER_SIZE + SIDEBAR_ICON_LEFT_OFFSET))
          : 0;
  layout.contentX = layout.dialogX + scaledTextPadding + scaledSidebarShift;
  layout.contentY = layout.dialogY + scaleY(TEXT_PADDING);
  layout.contentWidth =
      layout.dialogWidth - 2 * scaledTextPadding - scaledSidebarShift;
  layout.menuX = layout.dialogX + scaledMenuPadding + scaledSidebarShift;
  layout.menuWidth =
      layout.dialogWidth - 2 * scaledMenuPadding - scaledSidebarShift;
  layout.scaledFontHeight = scaleY(font.getMaxHeight());
  layout.scaledLineSpacing = scaleY(LINE_SPACING);
  layout.scaledOptionSpacing =
      scaleY(dialog.useCompactOptionSpacing() ? 1 : OPTION_SPACING);

  return layout;
}

std::vector<DialogOption>
DialogRenderer::getRenderableOptions(const Dialog &dialog) const {
  auto options = dialog.getOptions();
  for (auto &option : options) {
    if (option.isTypedInputControl()) {
      option.isInputField = true;
      continue;
    }
    if (!option.text.empty() &&
        (option.text.find_first_not_of('_') == std::string::npos ||
         option.isInputField || option.text == "Name:" ||
         option.text.back() == ':')) {
      option.isInputField = true;
      option.inputText = dialog.getInputText();
    }
  }
  return options;
}

std::vector<SDL_Rect>
DialogRenderer::calculateOptionRects(const Dialog &dialog,
                                     const Colonize::Font &font,
                                     const DialogLayout &layout) const {
  std::vector<SDL_Rect> optionRects;
  optionRects.reserve(dialog.getOptions().size());

  int contentY = layout.contentY;
  const bool compactInputLabelLayout = dialog.isCompactInputLayout();

  auto wrappedLines = wrapFormattedLines(dialog.getProcessedLines(),
                                         layout.contentOrigWidth, font);
  int textHeight = 0;
  for (const auto &line : wrappedLines) {
    if (line.underscore) {
      if (compactInputLabelLayout) {
        continue;
      }
      textHeight += layout.scaledFontHeight / 2;
      continue;
    }

    if (line.newParagraph) {
      textHeight += layout.scaledFontHeight;
    }

    textHeight += layout.scaledFontHeight + layout.scaledLineSpacing;
  }

  if (dialog.getHeaderUnitIcon().has_value()) {
    textHeight = std::max(textHeight, scaleY(16));
  }
  contentY += textHeight;

  const auto renderableOptions = getRenderableOptions(dialog);
  if (!renderableOptions.empty()) {
    int textToMenuSpacing = compactInputLabelLayout
                                ? COMPACT_INPUT_LABEL_SPACING
                                : TEXT_TO_MENU_SPACING;
    contentY -= layout.scaledLineSpacing;
    contentY += scaleY(textToMenuSpacing);
  }

  if (layout.isOptionListScrollable) {
    contentY += scaleY(layout.scrollIndicatorOrigHeight);
  }

  const int firstVis = std::max(0, layout.firstVisibleOption);
  const int endVis = std::min(static_cast<int>(renderableOptions.size()),
                              firstVis + std::max(0, layout.visibleOptionCount));
  for (int i = 0; i < static_cast<int>(renderableOptions.size()); ++i) {
    if (i < firstVis || i >= endVis) {
      optionRects.push_back(SDL_Rect{0, 0, 0, 0});
      continue;
    }
    const auto &option = renderableOptions[i];
    int optionHeight = layout.scaledFontHeight;
    if (option.unitIcon.has_value()) {
      optionHeight = std::max(optionHeight, scaleY(16));
    }
    if (option.isInputField) {
      optionHeight += std::max(
          1, scaleY(INPUT_FIELD_PADDING + INPUT_FIELD_TOP_PADDING_EXTRA));
      optionHeight += std::max(1, scaleY(INPUT_FIELD_PADDING));
    }

    int top = option.isInputField ? contentY
                                  : (contentY - scaleY(MENU_HIGHLIGHT_PAD));
    int height = option.isInputField
                     ? optionHeight
                     : (optionHeight + scaleY(MENU_HIGHLIGHT_PAD));
    optionRects.push_back(
        SDL_Rect{layout.menuX, top, layout.menuWidth, height});
    contentY += optionHeight + layout.scaledOptionSpacing;
  }

  return optionRects;
}

const Colonize::Font &
DialogRenderer::getDialogFont(const Dialog &dialog) const {
  const Colonize::Font *normalFont =
      _fontManager ? _fontManager->getNormalFont() : nullptr;
  const Colonize::Font *tinyFont =
      _fontManager ? _fontManager->getTinyFont() : nullptr;
  const Colonize::Font *smallFont =
      _fontManager ? _fontManager->getSmallFont() : nullptr;
  const Colonize::Font *compactFont = tinyFont ? tinyFont : smallFont;
  if (!compactFont)
    compactFont = normalFont;
  bool useSmallFont = dialog.useSmallFont() && (tinyFont || smallFont);
  const Colonize::Font *selected =
      useSmallFont ? compactFont : (normalFont ? normalFont : compactFont);
  assert(selected != nullptr &&
         "DialogRenderer: no valid font available in FontManager");
  return *selected;
}

void DialogRenderer::renderDialog(const Dialog &dialog, bool showFrame) {
  assert(_renderer != nullptr &&
         "DialogRenderer::renderDialog called with null renderer");
  if (!_renderer)
    return;
  if (!_fontManager || !_fontManager->isReady()) {
    return; // No fonts loaded
  }

  const Colonize::Font &font = getDialogFont(dialog);
  DialogLayout layout = calculateDialogLayout(dialog, font);

  // 1. Render dialog background
  if (showFrame) {
    renderDialogBox(layout.dialogX, layout.dialogY, layout.dialogWidth,
                    layout.dialogHeight);
  }

  // 2. Render portrait on top of dialog box so it authentically overlaps
  if (layout.hasPortrait && _assetManager) {
    auto sheet = _assetManager->loadSpriteSheet(dialog.getPortraitAsset());
    if (sheet && sheet->getSpriteCount() > 0) {
      SDL_Texture *tex = sheet->getSprite(0);
      if (tex) {
        SDL_Rect dest = {layout.portraitX, layout.portraitY,
                         layout.portraitWidth, layout.portraitHeight};
        SDL_RenderCopy(_renderer, tex, nullptr, &dest);

        // Authentic MS-DOS King pinky-ring animation (VICEROY.EXE 0x6b942,
        // 0x6d440, 0x6e4a4): composite KING2.SS (8 frames) at the exact same
        // rect on top of KING.SS, advancing 0 -> 7 and holding on frame 7.
        if (Dialog::isKingPortraitAsset(dialog.getPortraitAsset())) {
          auto overlaySheet = _assetManager->loadSpriteSheet("KING2.SS");
          if (overlaySheet && overlaySheet->getSpriteCount() > 0) {
            size_t frameIdx = 0;
            if (dialog.hasExplicitPortraitAnimation()) {
              frameIdx = dialog.getPortraitOverlayFrame(
                  overlaySheet->getSpriteCount());
            } else {
              const uint32_t nowTicks = SDL_GetTicks();
              const uint64_t dlgId = dialog.getInstanceId();
              if (_trackedKingDialogId != dlgId) {
                _trackedKingDialogId = dlgId;
                _trackedKingStartTicks = nowTicks;
              }
              const float elapsedSec =
                  static_cast<float>(nowTicks - _trackedKingStartTicks) /
                  1000.0f;
              frameIdx = Dialog::computeKingRingFrame(
                  elapsedSec, overlaySheet->getSpriteCount());
            }
            if (SDL_Texture *overlayTex = overlaySheet->getSprite(frameIdx)) {
              SDL_RenderCopy(_renderer, overlayTex, nullptr, &dest);
            }
          }
        } else if (_trackedKingDialogId == dialog.getInstanceId()) {
          _trackedKingDialogId = 0;
        }
      }
    }
  }

  // Render left sidebar icons if specified (departing ship, passengers, cargo)
  if (layout.sidebarOrigWidth > 0 && !dialog.getSidebarIcons().empty() &&
      _assetManager) {
    auto iconSheet = _assetManager->loadSpriteSheet("ICONS.SS");
    if (iconSheet && iconSheet->getSpriteCount() > 0) {
      int maxIconW = layout.sidebarOrigWidth - SIDEBAR_ICON_GAP;
      int curIconYOrig = 0;
      bool firstIcon = true;
      for (int spriteIdx : dialog.getSidebarIcons()) {
        if (spriteIdx < 0 ||
            static_cast<size_t>(spriteIdx) >= iconSheet->getSpriteCount()) {
          continue;
        }
        int sw = iconSheet->sprites[spriteIdx].width;
        int sh = iconSheet->sprites[spriteIdx].height;
        if (sw <= 0 || sh <= 0) {
          continue;
        }
        if (!firstIcon) {
          curIconYOrig += SIDEBAR_ICON_SPACING;
        }
        SDL_Texture *iconTex =
            iconSheet->getSprite(static_cast<size_t>(spriteIdx));
        if (iconTex) {
          int xOffsetOrig = (maxIconW > sw) ? (maxIconW - sw) / 2 : 0;
          SDL_Rect dest = {layout.sidebarIconX + scaleX(xOffsetOrig),
                           layout.contentY + scaleY(curIconYOrig),
                           scaleX(sw), scaleY(sh)};
          SDL_RenderCopy(_renderer, iconTex, nullptr, &dest);
        }
        curIconYOrig += sh;
        firstIcon = false;
      }
    }
  }

  // Render header unit icon if specified
  if (dialog.getHeaderUnitIcon().has_value()) {
    int iconScreenX = layout.contentX;
    int iconScreenY = layout.contentY;
    if (_assetManager) {
      auto icons = _assetManager->loadSpriteSheet("ICONS.SS");
      const Colonize::Font *tinyFont =
          _fontManager ? _fontManager->getTinyFont() : nullptr;
      if (icons && tinyFont) {
        _unitRenderer.render(
            _renderer, *icons, tinyFont, *dialog.getHeaderUnitIcon(),
            iconScreenX, iconScreenY, 1.0f, _scaleX, _scaleY, false,
            _palette.get(), _gameData, dialog.getHeaderUnitNation());
      }
    }
  }

  int contentY = layout.contentY;

  const bool compactInputLabelLayout = dialog.isCompactInputLayout();

  // Render text lines (with placeholder substitution and wrapping applied)
  auto wrappedLines = wrapFormattedLines(dialog.getProcessedLines(),
                                         layout.contentOrigWidth, font);
  int textHeight = 0;
  for (size_t lineIdx = 0; lineIdx < wrappedLines.size(); ++lineIdx) {
    const auto &line = wrappedLines[lineIdx];
    if (line.underscore) {
      if (compactInputLabelLayout) {
        continue;
      }
      // Spacing line
      textHeight += layout.scaledFontHeight / 2;
      continue;
    }

    if (line.newParagraph) {
      textHeight += layout.scaledFontHeight;
    }

    int lineX = layout.contentX;
    if (lineIdx == 0 && dialog.getHeaderUnitIcon().has_value()) {
      lineX += scaleX(21);
    }

    renderFormattedLine(line, lineX, contentY + textHeight, layout.contentWidth,
                        font);
    textHeight += layout.scaledFontHeight + layout.scaledLineSpacing;
  }

  if (dialog.getHeaderUnitIcon().has_value()) {
    textHeight = std::max(textHeight, scaleY(16));
  }
  contentY += textHeight;

  // Add spacing before options (4 pixels from last text line baseline)
  if (!dialog.getOptions().empty()) {
    int textToMenuSpacing = compactInputLabelLayout
                                ? COMPACT_INPUT_LABEL_SPACING
                                : TEXT_TO_MENU_SPACING;
    // Subtract line spacing that was added after last line, then add
    // text-to-menu gap
    contentY -= layout.scaledLineSpacing;
    contentY += scaleY(textToMenuSpacing);
  }

  auto drawScrollTriangle = [&](int stripY, int stripH, bool pointUp, bool active) {
    const SDL_Color col = active ? _colors.hotkey : _colors.textDisabled;
    const int cx = layout.menuX + layout.menuWidth / 2;
    const int triH = std::max(2, std::min(scaleY(4), stripH));
    const int halfBase = std::max(2, scaleX(3));
    const int triTopY = stripY + std::max(0, (stripH - triH) / 2);
    for (int row = 0; row < triH; ++row) {
      const int span = pointUp
          ? (row * halfBase) / std::max(1, triH - 1)
          : ((triH - 1 - row) * halfBase) / std::max(1, triH - 1);
      drawFilledRect(_renderer, col, cx - span, triTopY + row, span * 2 + 1, 1);
    }
  };

  auto options = getRenderableOptions(dialog);
  const int firstVis = std::max(0, layout.firstVisibleOption);
  const int endVis = std::min(static_cast<int>(options.size()),
                              firstVis + std::max(0, layout.visibleOptionCount));
  const int scrollStripH = layout.isOptionListScrollable
      ? scaleY(layout.scrollIndicatorOrigHeight)
      : 0;
  if (layout.isOptionListScrollable) {
    if (firstVis > 0) {
      drawScrollTriangle(contentY - scaleY(1), scrollStripH, true, true);
    }
    contentY += scrollStripH;
  }

  for (int i = firstVis; i < endVis; ++i) {
    bool isSelected = (i == dialog.getSelectedIndex());
    bool isOpenDropdown =
        dialog.isDropdownOpen() && (i == dialog.getOpenDropdownIndex());
    renderOption(options[i], layout.menuX, contentY, layout.menuWidth,
                 isSelected, dialog.isCheckbox(), font, isOpenDropdown);
    int optionHeight = layout.scaledFontHeight;
    if (options[i].unitIcon.has_value()) {
      optionHeight = std::max(optionHeight, scaleY(16));
    }
    if (options[i].isInputField) {
      optionHeight += std::max(
          1, scaleY(INPUT_FIELD_PADDING + INPUT_FIELD_TOP_PADDING_EXTRA));
      optionHeight += std::max(1, scaleY(INPUT_FIELD_PADDING));
    }
    contentY += optionHeight + layout.scaledOptionSpacing;
  }

  if (layout.isOptionListScrollable && endVis < static_cast<int>(options.size())) {
    const int bottomStripY = contentY - layout.scaledOptionSpacing + scaleY(1);
    drawScrollTriangle(bottomStripY, scrollStripH, false, true);
  }

  // Render open dropdown popup on top of all dialog elements
  if (dialog.isDropdownOpen()) {
    renderDropdownPopup(dialog, font, layout);
  }
}

SDL_Rect DialogRenderer::calculateDropdownBoxRect(
    const DialogOption &option, const SDL_Rect &optionRect,
    const Colonize::Font &font) const {
  int maxChoiceNativeW = calculateTextWidth("---", font);
  for (const auto &choice : option.choices) {
    maxChoiceNativeW = std::max(maxChoiceNativeW, calculateTextWidth(choice, font));
  }
  const int arrowNativeW = 10;
  const int boxPadNative = 6;
  const int desiredNativeW = std::max(52, maxChoiceNativeW + arrowNativeW + boxPadNative);
  const int maxAllowedW = std::max(scaleX(40), (optionRect.w * 56) / 100);
  const int boxW = std::min(scaleX(desiredNativeW), maxAllowedW);
  const int rightEdge = optionRect.x + optionRect.w - scaleX(2);
  const int boxX = std::max(optionRect.x, rightEdge - boxW);
  return SDL_Rect{boxX, optionRect.y, boxW, optionRect.h};
}

DialogRenderer::DropdownPopupLayout
DialogRenderer::calculateDropdownPopupLayout(
    const Dialog &dialog, const Colonize::Font &font,
    const DialogLayout &layout) const {
  DropdownPopupLayout popup;
  if (!dialog.isDropdownOpen()) {
    return popup;
  }
  const int openIdx = dialog.getOpenDropdownIndex();
  const auto options = getRenderableOptions(dialog);
  if (openIdx < 0 || openIdx >= static_cast<int>(options.size())) {
    return popup;
  }
  const auto &opt = options[openIdx];
  if (!opt.isDropdown() || opt.choices.empty()) {
    return popup;
  }

  const auto optionRects = calculateOptionRects(dialog, font, layout);
  if (openIdx >= static_cast<int>(optionRects.size())) {
    return popup;
  }
  const SDL_Rect boxRect = calculateDropdownBoxRect(opt, optionRects[openIdx], font);

  int maxChoiceScaledW = 0;
  for (const auto &choice : opt.choices) {
    maxChoiceScaledW = std::max(maxChoiceScaledW, scaleX(calculateTextWidth(choice, font)));
  }

  const int frameInsetX = std::max(3, scaleX(BORDER_SIZE + 1));
  const int frameInsetY = std::max(3, scaleY(BORDER_SIZE + 1));
  const int itemPadX = std::max(3, scaleX(3));
  const int itemPadY = std::max(1, scaleY(1));
  const int rowH = layout.scaledFontHeight + itemPadY * 2;
  const int popupW = std::max(boxRect.w, maxChoiceScaledW + itemPadX * 2 + frameInsetX * 2);
  const int totalH = static_cast<int>(opt.choices.size()) * rowH + frameInsetY * 2;

  const int screenMargin = std::max(2, scaleY(2));
  int popupX = boxRect.x + boxRect.w - popupW;
  popupX = std::clamp(popupX, screenMargin, std::max(screenMargin, _screenWidth - screenMargin - popupW));

  int popupY = boxRect.y + boxRect.h;
  if (popupY + totalH > _screenHeight - screenMargin &&
      boxRect.y - totalH >= screenMargin) {
    popupY = boxRect.y - totalH;
  }
  popupY = std::clamp(popupY, screenMargin, std::max(screenMargin, _screenHeight - screenMargin - totalH));

  popup.popupRect = SDL_Rect{popupX, popupY, popupW, totalH};
  popup.itemRects.reserve(opt.choices.size());
  const int innerW = std::max(1, popupW - frameInsetX * 2);
  int curY = popupY + frameInsetY;
  for (size_t i = 0; i < opt.choices.size(); ++i) {
    popup.itemRects.push_back(SDL_Rect{popupX + frameInsetX, curY, innerW, rowH});
    curY += rowH;
  }
  return popup;
}

std::optional<int>
DialogRenderer::getDropdownChoiceAtPoint(const Dialog &dialog, int screenX,
                                         int screenY) const {
  if (!_fontManager || !_fontManager->isReady() || !dialog.isDropdownOpen()) {
    return std::nullopt;
  }
  const Colonize::Font &font = getDialogFont(dialog);
  DialogLayout layout = calculateDialogLayout(dialog, font);
  DropdownPopupLayout popup = calculateDropdownPopupLayout(dialog, font, layout);
  SDL_Point point{screenX, screenY};
  for (size_t i = 0; i < popup.itemRects.size(); ++i) {
    if (SDL_PointInRect(&point, &popup.itemRects[i])) {
      return static_cast<int>(i);
    }
  }
  return std::nullopt;
}

SDL_Rect DialogRenderer::calculateInputBrowseButtonRect(
    const DialogOption &option, const SDL_Rect &optionRect,
    const Colonize::Font &font) const {
  if (!option.isBrowseableInput() || optionRect.w <= 0 || optionRect.h <= 0) {
    return SDL_Rect{0, 0, 0, 0};
  }
  const int scaledMenuTextIndent = scaleX(MENU_TEXT_INDENT);
  const int scaledFontHeight = scaleY(font.getMaxHeight());
  const int innerPadTop =
      std::max(1, scaleY(INPUT_FIELD_PADDING + INPUT_FIELD_TOP_PADDING_EXTRA));
  const int innerPadBottom = std::max(1, scaleY(INPUT_FIELD_PADDING));
  const int btnH = scaledFontHeight + innerPadTop + innerPadBottom;
  const int btnW = std::max(scaleX(16), scaleX(calculateTextWidth("...", font)) + scaleX(6));
  const int btnX = optionRect.x + optionRect.w - scaledMenuTextIndent - btnW;
  return SDL_Rect{btnX, optionRect.y, btnW, btnH};
}

std::optional<int> DialogRenderer::getInputBrowseButtonOptionAtPoint(
    const Dialog &dialog, int screenX, int screenY) const {
  if (!_fontManager || !_fontManager->isReady()) {
    return std::nullopt;
  }

  const Colonize::Font &font = getDialogFont(dialog);
  DialogLayout layout = calculateDialogLayout(dialog, font);
  auto optionRects = calculateOptionRects(dialog, font, layout);
  const auto renderableOptions = getRenderableOptions(dialog);

  SDL_Point point{screenX, screenY};
  for (size_t index = 0; index < optionRects.size() && index < renderableOptions.size(); ++index) {
    if (optionRects[index].w <= 0 || optionRects[index].h <= 0) {
      continue;
    }
    if (!renderableOptions[index].isBrowseableInput()) {
      continue;
    }
    const SDL_Rect btnRect =
        calculateInputBrowseButtonRect(renderableOptions[index], optionRects[index], font);
    if (btnRect.w > 0 && btnRect.h > 0 && SDL_PointInRect(&point, &btnRect)) {
      return static_cast<int>(index);
    }
  }
  return std::nullopt;
}

bool DialogRenderer::isPointInOpenDropdown(const Dialog &dialog, int screenX,
                                           int screenY) const {
  if (!_fontManager || !_fontManager->isReady() || !dialog.isDropdownOpen()) {
    return false;
  }
  const Colonize::Font &font = getDialogFont(dialog);
  DialogLayout layout = calculateDialogLayout(dialog, font);
  DropdownPopupLayout popup = calculateDropdownPopupLayout(dialog, font, layout);
  SDL_Point point{screenX, screenY};
  return SDL_PointInRect(&point, &popup.popupRect) == SDL_TRUE;
}

std::optional<int> DialogRenderer::getOptionIndexAtPoint(const Dialog &dialog,
                                                         int screenX,
                                                         int screenY) const {
  if (!_fontManager || !_fontManager->isReady()) {
    return std::nullopt;
  }

  const Colonize::Font &font = getDialogFont(dialog);
  DialogLayout layout = calculateDialogLayout(dialog, font);
  auto optionRects = calculateOptionRects(dialog, font, layout);

  for (size_t index = 0; index < optionRects.size(); ++index) {
    if (optionRects[index].w <= 0 || optionRects[index].h <= 0) {
      continue;
    }
    SDL_Point point{screenX, screenY};
    if (SDL_PointInRect(&point, &optionRects[index])) {
      return static_cast<int>(index);
    }
  }

  return std::nullopt;
}

bool DialogRenderer::isPointInDialog(const Dialog &dialog, int screenX,
                                     int screenY) const {
  if (!_fontManager || !_fontManager->isReady()) {
    return false;
  }

  const Colonize::Font &font = getDialogFont(dialog);
  DialogLayout layout = calculateDialogLayout(dialog, font);
  SDL_Point point{screenX, screenY};
  SDL_Rect dialogRect{layout.dialogX, layout.dialogY, layout.dialogWidth,
                      layout.dialogHeight};
  if (SDL_PointInRect(&point, &dialogRect)) {
    return true;
  }
  if (isPointInOpenDropdown(dialog, screenX, screenY)) {
    return true;
  }
  if (layout.hasPortrait) {
    SDL_Rect portraitRect{layout.portraitX, layout.portraitY,
                          layout.portraitWidth, layout.portraitHeight};
    if (SDL_PointInRect(&point, &portraitRect)) {
      return true;
    }
  }
  return false;
}

void DialogRenderer::renderDialogBox(int x, int y, int width, int height) {
  assert(_renderer != nullptr &&
         "DialogRenderer::renderDialogBox called with null renderer");
  if (!_renderer)
    return;
  // Try to use wood tile background if asset manager is available
  bool drewBackground = false;

  if (_assetManager) {
    auto woodTile = _assetManager->loadSpriteSheet("WOODTILE.SS");
    if (woodTile && woodTile->getSpriteCount() > 0) {
      SDL_Texture *tileTexture = woodTile->getSprite(0);
      if (tileTexture) {
        SDL_Rect destRect = {x, y, width, height};
        drewBackground = fillTiledTexture(_renderer, tileTexture, destRect,
                                          nullptr, _scaleX, _scaleY);
      }
    }
  }

  // Fall back to solid color if wood tile not available
  if (!drewBackground) {
    drawFilledRect(_renderer, _colors.background, x, y, width, height);
  }

  // Draw border
  renderBorder(x, y, width, height, BORDER_THICKNESS);
}

void DialogRenderer::renderBorder(int x, int y, int width, int height,
                                  int thickness) {
  (void)thickness;
  FrameColors frameColors;
  frameColors.outer = _palette ? colorFromPaletteIndex(_palette, 0) : _colors.fontShadow;
  frameColors.border = _colors.border;
  frameColors.highlight = _colors.borderHighlight;
  frameColors.shadow = _colors.borderShadow;
  frameColors.background = _colors.background;

  WindowFrameRenderer::drawDialogFrame(_renderer, x, y, width, height, _scaleX, _scaleY, frameColors);
}

void DialogRenderer::renderFormattedLine(const Colonize::FormattedText &line,
                                         int x, int y, int maxWidth,
                                         const Colonize::Font &font) {
  // Calculate total width for centering (in scaled units)
  int totalWidth = 0;
  for (const auto &span : line.spans) {
    totalWidth += scaleX(calculateTextWidth(span.text, font));
  }

  int startX = x;
  if (line.centered) {
    startX = x + (maxWidth - totalWidth) / 2;
  }

  int currentX = startX;

  for (const auto &span : line.spans) {
    SDL_Color color = span.emphasized ? _colors.emphasis : _colors.text;
    renderText(span.text, currentX, y, font, color, TextAlign::Left,
               &_colors.hotkey);
    currentX += scaleX(calculateTextWidth(span.text, font));
  }
}

void DialogRenderer::renderText(const std::string &text, int x, int y,
                                const Colonize::Font &font, SDL_Color color,
                                TextAlign align, const SDL_Color *hotkeyColor) {
  if (text.empty())
    return;

  // Calculate scaled text width for alignment
  int scaledTextWidth = 0;
  if (align != TextAlign::Left) {
    scaledTextWidth = scaleX(calculateTextWidth(text, font));
  }

  int startX = x;
  if (align == TextAlign::Center) {
    startX = x - scaledTextWidth / 2;
  } else if (align == TextAlign::Right) {
    startX = x - scaledTextWidth;
  }

  int currentX = startX;
  int fontHeight = font.getMaxHeight();
  int scaledFontHeight = scaleY(fontHeight);
  bool highlightNext = false;

  for (size_t index = 0; index < text.size(); ++index) {
    char c = text[index];

    if (c == '~' && index + 1 < text.size()) {
      highlightNext = true;
      continue;
    }

    if (c == ' ') {
      int spaceWidth = font.getCharWidth(' ');
      if (spaceWidth == 0)
        spaceWidth = 4; // Default space width
      currentX += scaleX(spaceWidth);
      highlightNext = false;
      continue;
    }

    const SDL_Color drawColor =
        (highlightNext && hotkeyColor) ? *hotkeyColor : color;
    const SDL_Color *overrideHighlight =
        (highlightNext && hotkeyColor) ? &_colors.hotkeyHighlight : nullptr;
    const CharacterTexture *charTex =
        getCharTextureInfo(c, font, drawColor, overrideHighlight);
    if (charTex && charTex->texture) {
      int charWidth = charTex->charWidth;
      int scaledCharWidth = scaleX(charWidth);
      int scaledTexWidth = scaleX(charTex->width);
      // Destination rect uses actual texture width to include shadow
      SDL_Rect dstRect = {currentX, y, scaledTexWidth, scaledFontHeight};
      // Source rect is full texture
      SDL_Rect srcRect = {0, 0, charTex->width, charTex->height};
      SDL_RenderCopy(_renderer, charTex->texture, &srcRect, &dstRect);
      // Advance by logical character width (not including shadow overlap)
      currentX += scaledCharWidth;
    }

    highlightNext = false;
  }
}

SDL_Color DialogRenderer::getFontHighlightColor(SDL_Color color) const {
  if (sameColor(color, _colors.textDisabled)) {
    return _colors.textDisabled;
  }
  if (sameColor(color, _colors.hotkey)) {
    return _colors.hotkeyHighlight;
  }
  if (sameColor(color, _colors.emphasis)) {
    return _colors.emphasisHighlight;
  }
  return _colors.textHighlight;
}

SDL_Color DialogRenderer::getFontShadowColor(SDL_Color /*color*/) const {
  return _colors.fontShadow;
}

const CharacterTexture *
DialogRenderer::getCharTextureInfo(char c, const Colonize::Font &font,
                                   SDL_Color color,
                                   const SDL_Color *overrideHighlight) {
  if (!_fontManager)
    return nullptr;

  // Create cache key from char, font pointer, and color
  SDL_Color highlightColor =
      overrideHighlight ? *overrideHighlight : getFontHighlightColor(color);
  SDL_Color shadowColor = getFontShadowColor(color);

  auto hashCombine = [](uint64_t seed, uint64_t value) {
    return seed ^ (value + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2));
  };

  uint64_t key =
      hashCombine(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(&font)),
                  static_cast<uint64_t>(static_cast<unsigned char>(c)));
  key = hashCombine(key, static_cast<uint64_t>(color.r) << 24 |
                             static_cast<uint64_t>(color.g) << 16 |
                             static_cast<uint64_t>(color.b) << 8 |
                             static_cast<uint64_t>(color.a));
  key = hashCombine(key, static_cast<uint64_t>(highlightColor.r) << 24 |
                             static_cast<uint64_t>(highlightColor.g) << 16 |
                             static_cast<uint64_t>(highlightColor.b) << 8 |
                             static_cast<uint64_t>(highlightColor.a));
  key = hashCombine(key, static_cast<uint64_t>(shadowColor.r) << 24 |
                             static_cast<uint64_t>(shadowColor.g) << 16 |
                             static_cast<uint64_t>(shadowColor.b) << 8 |
                             static_cast<uint64_t>(shadowColor.a));

  auto it = _charCache.find(key);
  if (it != _charCache.end()) {
    return &it->second;
  }

  Colonize::TextRenderOptions renderOptions;
  renderOptions.textColor = SDLUtil::toRGBA(color);
  renderOptions.highlightColor = SDLUtil::toRGBA(highlightColor);
  renderOptions.shadowColor = SDLUtil::toRGBA(shadowColor);

  Colonize::RenderedText renderedText =
      font.renderText(std::string(1, c), renderOptions);
  if (renderedText.width <= 0 || renderedText.height <= 0 ||
      renderedText.pixels.empty()) {
    return nullptr;
  }
  SDL_Texture *texture =
      SDLUtil::createTextureFromRenderedText(_renderer, renderedText);

  if (texture) {
    CharacterTexture charTex;
    charTex.texture = texture;
    charTex.width = renderedText.width;
    charTex.height = renderedText.height;
    charTex.charWidth = font.getCharWidth(c); // Logical width for spacing
    auto result = _charCache.emplace(key, charTex);
    return &result.first->second;
  }

  return nullptr;
}

void DialogRenderer::renderOption(const DialogOption &option, int x, int y,
                                  int width, bool selected, bool isCheckbox,
                                  const Colonize::Font &font,
                                  bool isOpenDropdown) {
  // Scale dimensions
  int scaledFontHeight = scaleY(font.getMaxHeight());
  int scaledOptionHeight = option.unitIcon.has_value()
                               ? std::max(scaledFontHeight, scaleY(16))
                               : scaledFontHeight;
  int scaledCheckboxWidth = scaleX(CHECKBOX_SIZE);
  int scaledCheckboxHeight = scaleY(CHECKBOX_SIZE);
  int scaledCheckboxIndent = scaleX(CHECKBOX_INDENT);
  int scaledCheckboxMargin = scaleX(CHECKBOX_MARGIN);
  int scaledMenuTextIndent = scaleX(MENU_TEXT_INDENT);
  int scaledHighlightPad = scaleY(MENU_HIGHLIGHT_PAD);

  // Handle input field options (typed @type=input, underscores, or prompt
  // label like "Name:")
  if (option.isInputField) {
    int borderThickness = std::max(1, scaleY(INPUT_FIELD_BORDER));
    int innerPadX = std::max(1, scaleX(INPUT_FIELD_PADDING));
    int innerPadTop = std::max(
        1, scaleY(INPUT_FIELD_PADDING + INPUT_FIELD_TOP_PADDING_EXTRA));
    int innerPadBottom = std::max(1, scaleY(INPUT_FIELD_PADDING));

    int promptLabelWidth = 0;
    const bool hasPromptLabel =
        !option.text.empty() &&
        option.text.find_first_not_of('_') != std::string::npos;
    if (hasPromptLabel) {
      promptLabelWidth = scaleX(calculateTextWidth(option.text + " ", font));
    }

    int inputFieldHeight = scaledFontHeight + innerPadTop + innerPadBottom;
    const SDL_Rect fullOptionRect{x, y, width, inputFieldHeight};
    const SDL_Rect browseRect =
        calculateInputBrowseButtonRect(option, fullOptionRect, font);
    const int browseGap = (browseRect.w > 0) ? std::max(1, scaleX(2)) : 0;
    const int browseReservedW = (browseRect.w > 0) ? (browseRect.w + browseGap) : 0;

    int inputFieldWidth = 0;
    if (promptLabelWidth > 0) {
      inputFieldWidth = std::max(
          scaleX(44), width - scaledMenuTextIndent * 2 - promptLabelWidth - browseReservedW);
    } else if (browseReservedW > 0) {
      inputFieldWidth = std::max(
          scaleX(44), width - scaledMenuTextIndent * 2 - browseReservedW);
    } else {
      int textW = scaleX(calculateTextWidth(option.text, font));
      inputFieldWidth = (textW > 0) ? (textW + 2 * innerPadX)
                                    : (width - scaledMenuTextIndent * 2);
    }

    int boxX = (promptLabelWidth > 0)
                   ? (x + scaledMenuTextIndent + promptLabelWidth)
                   : (browseReservedW > 0
                          ? (x + scaledMenuTextIndent)
                          : (x + (width - inputFieldWidth) / 2));
    int boxY = y;

    if (hasPromptLabel) {
      if (selected && option.enabled && option.isTypedInputControl()) {
        const int labelHighlightW = std::max(0, boxX - scaleX(2) - x);
        if (labelHighlightW > 0) {
          drawFilledRect(_renderer, _colors.selected, x,
                         y - scaledHighlightPad, labelHighlightW,
                         inputFieldHeight + scaledHighlightPad);
        }
      }
      const SDL_Color labelColor =
          option.enabled ? (selected ? _colors.selectedText : _colors.text)
                         : _colors.textDisabled;
      renderText(option.text, x + scaledMenuTextIndent, y + innerPadTop, font,
                 labelColor, TextAlign::Left,
                 option.enabled ? &_colors.hotkey : nullptr);
    }

    const SDL_Color borderColor =
        !option.enabled ? _colors.textDisabled
                        : (selected ? _colors.hotkey : _colors.text);
    const SDL_Color valueColor =
        option.enabled ? _colors.text : _colors.textDisabled;

    // Draw 1px border around input field
    drawStrokedRect(_renderer, borderColor, borderThickness, boxX, boxY,
                    inputFieldWidth, inputFieldHeight);

    const int interiorX = boxX + borderThickness + innerPadX;
    const int interiorW =
        std::max(1, inputFieldWidth - (borderThickness + innerPadX) * 2);
    const SDL_Rect textClip{boxX + borderThickness, boxY + borderThickness,
                            std::max(1, inputFieldWidth - borderThickness * 2),
                            std::max(1, inputFieldHeight - borderThickness * 2)};
    SDL_Rect prevClip{};
    const bool hadClip = (SDL_RenderIsClipEnabled(_renderer) == SDL_TRUE);
    if (hadClip) {
      SDL_RenderGetClipRect(_renderer, &prevClip);
    }
    SDL_RenderSetClipRect(_renderer, &textClip);

    const int inputW = scaleX(calculateTextWidth(option.inputText, font));
    const int cursorW =
        (selected && option.enabled) ? scaleX(calculateTextWidth("_", font)) : 0;
    const int totalW = inputW + cursorW;
    const int scrollShift = (totalW > interiorW) ? (totalW - interiorW) : 0;
    int textX = interiorX - scrollShift;
    int textY = boxY + innerPadTop;

    // Render input text inside the box
    if (!option.inputText.empty()) {
      renderText(option.inputText, textX, textY, font, valueColor);
    }

    // Draw cursor when selected and enabled
    if (selected && option.enabled) {
      int cursorX = textX + inputW;
      renderText("_", cursorX, textY, font, valueColor);
    }

    SDL_RenderSetClipRect(_renderer, hadClip ? &prevClip : nullptr);

    if (browseRect.w > 0 && browseRect.h > 0) {
      drawFilledRect(_renderer, _colors.selected, browseRect.x, browseRect.y,
                     browseRect.w, browseRect.h);
      const SDL_Color btnBorder =
          !option.enabled ? _colors.textDisabled
                          : (selected ? _colors.hotkey : _colors.border);
      drawStrokedRect(_renderer, btnBorder, borderThickness, browseRect.x,
                      browseRect.y, browseRect.w, browseRect.h);
      if (browseRect.w > borderThickness * 4 && browseRect.h > borderThickness * 4) {
        drawFilledRect(_renderer, _colors.borderHighlight,
                       browseRect.x + borderThickness,
                       browseRect.y + borderThickness,
                       browseRect.w - borderThickness * 2, borderThickness);
        drawFilledRect(_renderer, _colors.borderShadow,
                       browseRect.x + borderThickness,
                       browseRect.y + browseRect.h - borderThickness * 2,
                       browseRect.w - borderThickness * 2, borderThickness);
      }
      const SDL_Color dotsColor =
          !option.enabled ? _colors.textDisabled
                          : (selected ? _colors.selectedText : _colors.hotkey);
      const int dotsY =
          browseRect.y + std::max(0, (browseRect.h - scaledFontHeight) / 2);
      renderText("...", browseRect.x + browseRect.w / 2, dotsY, font,
                 dotsColor, TextAlign::Center);
    }
    return;
  }

  // Dropdown selector row (mixed nicely alongside checkbox/regular rows)
  if (option.isDropdown()) {
    const SDL_Rect rowRect{x, y - scaledHighlightPad, width,
                           scaledOptionHeight + scaledHighlightPad};
    const SDL_Rect boxRect = calculateDropdownBoxRect(option, rowRect, font);

    if (selected) {
      const int labelHighlightW = std::max(0, boxRect.x - scaleX(2) - x);
      if (labelHighlightW > 0) {
        drawFilledRect(_renderer, _colors.selected, x, rowRect.y,
                       labelHighlightW, rowRect.h);
      }
    }

    const SDL_Color labelColor =
        option.enabled ? (selected ? _colors.selectedText : _colors.text)
                       : _colors.textDisabled;
    const int labelX = x + scaledMenuTextIndent;
    const int labelY = y + (scaledOptionHeight - scaledFontHeight) / 2;
    renderText(option.text, labelX, labelY, font, labelColor, TextAlign::Left,
               option.enabled ? &_colors.hotkey : nullptr);

    // Recessed beveled selector box strictly using VICEROY.PAL colors
    drawFilledRect(_renderer, _colors.selected, boxRect.x, boxRect.y,
                   boxRect.w, boxRect.h);
    const int borderThick = std::max(1, scaleY(1));
    const SDL_Color outerBorder =
        (isOpenDropdown || selected) ? _colors.hotkey : _colors.border;
    drawStrokedRect(_renderer, outerBorder, borderThick, boxRect.x, boxRect.y,
                    boxRect.w, boxRect.h);
    if (boxRect.w > borderThick * 4 && boxRect.h > borderThick * 4) {
      drawFilledRect(_renderer, _colors.fontShadow, boxRect.x + borderThick,
                     boxRect.y + borderThick, boxRect.w - borderThick * 2,
                     borderThick);
      drawFilledRect(_renderer, _colors.borderHighlight,
                     boxRect.x + borderThick,
                     boxRect.y + boxRect.h - borderThick * 2,
                     boxRect.w - borderThick * 2, borderThick);
    }

    const int arrowAreaW = std::min(boxRect.w / 3, std::max(scaleX(9), boxRect.h));
    const int dividerX = boxRect.x + boxRect.w - arrowAreaW;
    drawFilledRect(_renderer, _colors.borderShadow, dividerX,
                   boxRect.y + borderThick, borderThick,
                   std::max(1, boxRect.h - borderThick * 2));

    const std::string activeChoice = option.getSelectedChoice();
    if (!activeChoice.empty()) {
      const int textPadX = std::max(2, scaleX(3));
      const SDL_Rect textClip{boxRect.x + textPadX, boxRect.y + 1,
                              std::max(1, dividerX - boxRect.x - textPadX * 2),
                              std::max(1, boxRect.h - 2)};
      SDL_Rect prevClip{};
      SDL_RenderGetClipRect(_renderer, &prevClip);
      const bool hadClip = (prevClip.w > 0 && prevClip.h > 0);
      SDL_RenderSetClipRect(_renderer, &textClip);
      const SDL_Color valueColor =
          option.enabled ? (selected ? _colors.selectedText : _colors.emphasis)
                         : _colors.textDisabled;
      const int choiceTextY =
          boxRect.y + std::max(0, (boxRect.h - scaledFontHeight) / 2);
      renderText(activeChoice, textClip.x, choiceTextY, font, valueColor,
                 TextAlign::Left);
      SDL_RenderSetClipRect(_renderer, hadClip ? &prevClip : nullptr);
    }

    // Crisp palette-colored indicator triangle centered inside arrow button
    const SDL_Color arrowCol =
        option.enabled ? (selected ? _colors.selectedText : _colors.hotkey)
                       : _colors.textDisabled;
    const int arrowCx = dividerX + arrowAreaW / 2;
    const int triHalfBase = std::max(2, std::min(arrowAreaW / 3, boxRect.h / 4));
    const int triHeight = std::max(2, triHalfBase + 1);
    const int triTopY = boxRect.y + (boxRect.h - triHeight) / 2;
    for (int row = 0; row < triHeight; ++row) {
      const int span = isOpenDropdown
          ? (row * triHalfBase) / std::max(1, triHeight - 1)
          : ((triHeight - 1 - row) * triHalfBase) / std::max(1, triHeight - 1);
      drawFilledRect(_renderer, arrowCol, arrowCx - span, triTopY + row,
                     span * 2 + 1, 1);
    }
    return;
  }

  // Draw selection highlight (full width, 1 pixel padding above text)
  if (selected) {
    drawFilledRect(_renderer, _colors.selected, x, y - scaledHighlightPad,
                   width, scaledOptionHeight + scaledHighlightPad);
  }

  // Indent text within menu item
  int textX = x + scaledMenuTextIndent;

  if (option.unitIcon.has_value()) {
    int iconScreenX = x + scaleX(2);
    int iconScreenY = y + (scaledOptionHeight - scaleY(16)) / 2;
    int iconScreenW = scaleX(16);
    int iconScreenH = scaleY(16);

    if (_assetManager) {
      auto icons = _assetManager->loadSpriteSheet("ICONS.SS");
      const Colonize::Font *tinyFont =
          _fontManager ? _fontManager->getTinyFont() : nullptr;
      if (icons && tinyFont) {
        _unitRenderer.render(
            _renderer, *icons, tinyFont, *option.unitIcon,
            iconScreenX, iconScreenY, 1.0f, _scaleX, _scaleY, false,
            _palette.get(), _gameData, option.unitIcon->owner);
      }
    }

    // The active unit is surrounded by a white rectangle
    if (option.isActiveUnit) {
      const SDL_Color whiteColor =
          colorFromPaletteIndex(_palette, PaletteIndex::White);
      const int borderThickness = std::max(1, scaleX(1));
      drawStrokedRect(_renderer, whiteColor, borderThickness, iconScreenX,
                      iconScreenY, iconScreenW, iconScreenH);
    }

    textX = iconScreenX + iconScreenW + scaleX(4);
  } else if (option.isCheckboxControl(isCheckbox)) {
    int checkboxX = x + scaledCheckboxIndent;
    int checkboxY = y + (scaledFontHeight - scaledCheckboxHeight) / 2;

    // Original DOS Colonization checkbox (7x7 footprint: 6x6 circle + 1px drop
    // shadow/bevel) 0 = Transparent, 1 = Gold, 2 = Black (groove/shadow), 3 =
    // Brown Highlight (bottom bevel)
    static constexpr uint8_t kUncheckedPattern[7][7] = {
        {0, 1, 1, 1, 1, 2, 0}, {1, 1, 2, 2, 1, 1, 2}, {1, 2, 2, 2, 2, 1, 2},
        {1, 2, 2, 2, 2, 1, 2}, {1, 1, 2, 2, 1, 1, 2}, {3, 1, 1, 1, 1, 2, 0},
        {0, 3, 3, 3, 3, 0, 0}};

    static constexpr uint8_t kCheckedPattern[7][7] = {
        {0, 1, 1, 1, 1, 2, 0}, {1, 1, 2, 2, 1, 1, 2}, {1, 2, 1, 1, 2, 1, 2},
        {1, 2, 1, 1, 2, 1, 2}, {1, 1, 2, 2, 1, 1, 2}, {3, 1, 1, 1, 1, 2, 0},
        {0, 3, 3, 3, 3, 0, 0}};

    const auto &pattern = option.checked ? kCheckedPattern : kUncheckedPattern;
    const SDL_Color goldColor = _colors.checkbox;
    const SDL_Color blackColor = _colors.fontShadow;
    const SDL_Color highlightColor = _colors.textHighlight;

    for (int row = 0; row < 7; ++row) {
      int py0 = checkboxY + scaleY(row);
      int py1 = checkboxY + scaleY(row + 1);
      int rowHeight = py1 - py0;

      int col = 0;
      while (col < 7) {
        uint8_t type = pattern[row][col];
        if (type == 0) {
          ++col;
          continue;
        }
        int startCol = col;
        while (col < 7 && pattern[row][col] == type) {
          ++col;
        }
        int px0 = checkboxX + scaleX(startCol);
        int px1 = checkboxX + scaleX(col);
        SDL_Rect spanRect = {px0, py0, px1 - px0, rowHeight};

        if (type == 1) {
          drawFilledRect(_renderer, goldColor, spanRect);
        } else if (type == 2) {
          drawFilledRect(_renderer, blackColor, spanRect);
        } else if (type == 3) {
          drawFilledRect(_renderer, highlightColor, spanRect);
        }
      }
    }

    textX = checkboxX + scaledCheckboxWidth + scaledCheckboxMargin;
  }

  // Draw option text (keep same color even when selected)
  SDL_Color textColor = option.enabled ? _colors.text : _colors.textDisabled;

  // Handle hotkey highlighting
  std::string displayText = option.text;
  int textY = y + (scaledOptionHeight - scaledFontHeight) / 2;
  renderText(displayText, textX, textY, font, textColor, TextAlign::Left,
             option.enabled ? &_colors.hotkey : nullptr);

  if (!option.rightText.empty()) {
    SDL_Color rightCol;
    if (option.rightTextColor.has_value()) {
      rightCol = *option.rightTextColor;
    } else {
      rightCol = option.enabled ? textColor : _colors.textDisabled;
    }
    int rightX = x + width - scaledMenuTextIndent;
    renderText(option.rightText, rightX, textY, font, rightCol,
               TextAlign::Right);
  }
}

void DialogRenderer::renderDropdownPopup(const Dialog &dialog,
                                         const Colonize::Font &font,
                                         const DialogLayout &layout) {
  const DropdownPopupLayout popup =
      calculateDropdownPopupLayout(dialog, font, layout);
  if (popup.itemRects.empty()) {
    return;
  }

  const int openIdx = dialog.getOpenDropdownIndex();
  const auto &options = dialog.getOptions();
  if (openIdx < 0 || openIdx >= static_cast<int>(options.size())) {
    return;
  }
  const auto &opt = options[openIdx];
  const int highlightIdx = dialog.getDropdownHighlightIndex();
  const int scaledFontHeight = layout.scaledFontHeight;
  const int itemPadX = std::max(3, scaleX(3));

  WindowFrameRenderer::drawDropShadow(_renderer, popup.popupRect,
                                      std::max(1, scaleX(3)),
                                      std::max(1, scaleY(3)));
  renderDialogBox(popup.popupRect.x, popup.popupRect.y, popup.popupRect.w,
                  popup.popupRect.h);

  for (size_t i = 0; i < opt.choices.size() && i < popup.itemRects.size(); ++i) {
    const SDL_Rect &itemRect = popup.itemRects[i];
    const bool isHighlighted = (static_cast<int>(i) == highlightIdx);
    const bool isCurrent = (static_cast<int>(i) == opt.selectedChoiceIndex);
    if (isHighlighted) {
      drawFilledRect(_renderer, _colors.selected, itemRect.x, itemRect.y,
                     itemRect.w, itemRect.h);
    }
    const SDL_Color col = isHighlighted
        ? _colors.selectedText
        : (isCurrent ? _colors.emphasis : _colors.text);
    const int textY = itemRect.y + std::max(0, (itemRect.h - scaledFontHeight) / 2);
    renderText(opt.choices[i], itemRect.x + itemPadX, textY, font, col,
               TextAlign::Left);
  }
}

int DialogRenderer::calculateTextWidth(const std::string &text,
                                       const Colonize::Font &font) const {
  int width = 0;
  for (size_t index = 0; index < text.size(); ++index) {
    char c = text[index];
    if (c == '~' && index + 1 < text.size()) {
      continue;
    }
    int charWidth = font.getCharWidth(c);
    if (charWidth == 0 && c == ' ') {
      charWidth = 4; // Default space width
    }
    width += charWidth;
  }
  return width;
}

std::vector<Colonize::FormattedText> DialogRenderer::wrapFormattedLines(
    const std::vector<Colonize::FormattedText> &lines, int maxWidth,
    const Colonize::Font &font) const {

  if (maxWidth <= 0)
    return lines;

  std::vector<Colonize::FormattedText> result;
  const int spaceWidth = calculateTextWidth(" ", font);

  struct WordToken {
    std::string text;
    bool emphasized = false;
    char hotkey = '\0';
    bool spaceBefore = true;
  };

  size_t lineIdx = 0;
  while (lineIdx < lines.size()) {
    const auto &line = lines[lineIdx];

    // Non-flowable lines (empty, underscore, centered): process individually
    if (line.spans.empty() || line.underscore || line.centered) {
      int totalWidth = 0;
      for (const auto &span : line.spans) {
        totalWidth += calculateTextWidth(span.text, font);
      }
      if (line.spans.empty() || line.underscore || totalWidth <= maxWidth) {
        result.push_back(line);
        lineIdx++;
        continue;
      }
    }

    // Collect all consecutive flowable lines in this paragraph
    std::vector<WordToken> tokens;
    bool isFirstLine = true;
    bool hadSpacePending = false;
    Colonize::FormattedText paraHeader;
    paraHeader.centered = line.centered;
    paraHeader.newParagraph = line.newParagraph;
    paraHeader.underscore = false;

    while (lineIdx < lines.size()) {
      const auto &curLine = lines[lineIdx];
      if (!isFirstLine && (line.centered || curLine.spans.empty() || curLine.underscore || curLine.centered || curLine.newParagraph)) {
        break;
      }
      if (!isFirstLine) {
        hadSpacePending = true;
      }

      for (const auto &span : curLine.spans) {
        const std::string &str = span.text;
        size_t pos = 0;
        while (pos < str.size()) {
          bool sawSpace = false;
          while (pos < str.size() && (str[pos] == ' ' || str[pos] == '\t')) {
            sawSpace = true;
            pos++;
          }
          if (pos >= str.size()) {
            if (sawSpace) {
              hadSpacePending = true;
            }
            break;
          }
          if (sawSpace) {
            hadSpacePending = true;
          }
          size_t wordStart = pos;
          while (pos < str.size() && str[pos] != ' ' && str[pos] != '\t') {
            pos++;
          }
          WordToken tok;
          tok.text = str.substr(wordStart, pos - wordStart);
          tok.emphasized = span.emphasized;
          tok.hotkey = span.hotkey;
          tok.spaceBefore = hadSpacePending;
          tokens.push_back(tok);
          hadSpacePending = false;
        }
      }

      isFirstLine = false;
      lineIdx++;
    }

    if (tokens.empty()) {
      result.push_back(line);
      continue;
    }

    Colonize::FormattedText currentLine;
    currentLine.centered = paraHeader.centered;
    currentLine.newParagraph = paraHeader.newParagraph;
    currentLine.underscore = false;
    int currentLineWidth = 0;

    for (size_t i = 0; i < tokens.size(); ++i) {
      const auto &tok = tokens[i];
      int tokenWidth = calculateTextWidth(tok.text, font);

      if (currentLine.spans.empty()) {
        Colonize::TextSpan s;
        s.text = tok.text;
        s.emphasized = tok.emphasized;
        s.hotkey = tok.hotkey;
        currentLine.spans.push_back(s);
        currentLineWidth = tokenWidth;
      } else {
        const int addSpaceWidth = tok.spaceBefore ? spaceWidth : 0;
        const std::string prefix = tok.spaceBefore ? " " : "";
        const int addWidth = addSpaceWidth + tokenWidth;
        if (currentLineWidth + addWidth <= maxWidth) {
          if (currentLine.spans.back().emphasized == tok.emphasized &&
              currentLine.spans.back().hotkey == tok.hotkey) {
            currentLine.spans.back().text += prefix + tok.text;
          } else {
            Colonize::TextSpan s;
            s.text = prefix + tok.text;
            s.emphasized = tok.emphasized;
            s.hotkey = tok.hotkey;
            currentLine.spans.push_back(s);
          }
          currentLineWidth += addWidth;
        } else {
          result.push_back(currentLine);

          currentLine = Colonize::FormattedText{};
          currentLine.centered = paraHeader.centered;
          currentLine.newParagraph = false;
          currentLine.underscore = false;

          Colonize::TextSpan s;
          s.text = tok.text;
          s.emphasized = tok.emphasized;
          s.hotkey = tok.hotkey;
          currentLine.spans.push_back(s);
          currentLineWidth = tokenWidth;
        }
      }
    }

    if (!currentLine.spans.empty()) {
      result.push_back(currentLine);
    }
  }

  return result;
}

int DialogRenderer::calculateDialogHeight(const Dialog &dialog,
                                          int width) const {
  if (!_fontManager || !_fontManager->isReady()) {
    // Estimate if no font loaded
    return 100;
  }

  const Colonize::Font &font = getDialogFont(dialog);
  int fontHeight = font.getMaxHeight();
  int height = TEXT_PADDING; // Top padding for text section

  const bool compactInputLabelLayout = dialog.isCompactInputLayout();

  int contentWidth =
      width > 0 ? width
                : dialog.getWidth().value_or(DEFAULT_WIDTH);
  auto wrappedLines =
      wrapFormattedLines(dialog.getProcessedLines(), contentWidth, font);

  // Calculate height for text lines
  int textHeight = 0;
  for (const auto &line : wrappedLines) {
    if (line.underscore) {
      if (compactInputLabelLayout) {
        continue;
      }
      textHeight += fontHeight / 2;
    } else {
      if (line.newParagraph) {
        textHeight += fontHeight;
      }
      textHeight += fontHeight + LINE_SPACING;
    }
  }

  if (dialog.getHeaderUnitIcon().has_value()) {
    textHeight = std::max(textHeight, 16);
  }
  height += textHeight;

  // Add spacing before options (replace line spacing with text-to-menu gap)
  if (!dialog.getOptions().empty()) {
    int textToMenuSpacing = compactInputLabelLayout
                                ? COMPACT_INPUT_LABEL_SPACING
                                : TEXT_TO_MENU_SPACING;
    height -= LINE_SPACING;      // Remove last line spacing
    height += textToMenuSpacing; // Add text-to-menu gap
  }

  // Calculate height for options
  int numOptions = static_cast<int>(dialog.getOptions().size());
  if (numOptions > 0) {
    int optSpacing = dialog.useCompactOptionSpacing() ? 1 : OPTION_SPACING;
    for (const auto &option : dialog.getOptions()) {
      bool isInputField =
          option.isTypedInputControl() ||
          (!option.text.empty() &&
           (option.text.find_first_not_of('_') == std::string::npos ||
            option.isInputField || option.text == "Name:" ||
            option.text.back() == ':'));
      int optionHeight = fontHeight;
      if (option.unitIcon.has_value()) {
        optionHeight = std::max(optionHeight, 16);
      }
      if (isInputField) {
        optionHeight += (INPUT_FIELD_PADDING + INPUT_FIELD_TOP_PADDING_EXTRA) +
                        INPUT_FIELD_PADDING;
      }
      height += optionHeight + optSpacing;
    }
    height -= optSpacing; // Remove spacing after last option
  }

  // Bottom padding (menu uses smaller margin)
  height += MENU_PADDING;

  SidebarMetrics sidebar = calculateSidebarMetrics(dialog);
  if (sidebar.hasIcons) {
    int minIconHeight = 2 * TEXT_PADDING + sidebar.iconColHeight;
    if (height < minIconHeight) {
      height = minIconHeight;
    }
  }

  return height;
}

} // namespace Viceroy
