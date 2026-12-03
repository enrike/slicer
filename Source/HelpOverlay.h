/*
    Slicer - 8-layer sample slicer with a 2D control field
    Copyright (C) 2026 ixi audio (www.ixi-audio.net)

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <https://www.gnu.org/licenses/>.

    SPDX-License-Identifier: GPL-3.0-or-later
*/

#pragma once

#include "UiKit.h"

/** Modal "quick help" panel drawn over the whole editor (Esc / click outside to close). */
class HelpOverlay : public juce::Component
{
public:
    HelpOverlay();
    ~HelpOverlay() override;

    std::function<void()> onClose;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    class Body;
    std::unique_ptr<Body> body;
    juce::Viewport viewport;
    ui::StyledButton closeBtn { "Close", ui::StyledButton::dark() };
    juce::Rectangle<int> panelBounds;
};
