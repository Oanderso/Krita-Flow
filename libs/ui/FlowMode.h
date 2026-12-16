// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

struct FlowMode {
    enum Workspace { Classic, Flow };
    Workspace workspace = Flow;
    bool bare = false;
    bool canvasOnly() const { return bare || workspace == Flow; }
    bool showFlow() const { return !bare && workspace == Flow; }
    // The native canvas-only command in Classic temporarily hides Classic.
    // Leaving canvas-only always restores Krita's normal window layout.
    void setCanvasOnly(bool enabled) {
        if (!enabled) workspace = Classic;
        bare = enabled && workspace == Classic;
    }
    void toggleControls() { bare = !bare; }
    void swapWorkspace() {
        workspace = workspace == Classic ? Flow : Classic;
        bare = false;
    }
};
