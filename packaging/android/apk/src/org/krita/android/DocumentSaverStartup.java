// SPDX-License-Identifier: GPL-2.0-or-later
package org.krita.android;

import java.util.function.Consumer;

/** One successful warm-up per activity. Android may deny a start behind the lock screen. */
final class DocumentSaverStartup {
    interface Request {
        boolean start();
    }

    private boolean started;

    void ensureStarted(Request request, Consumer<IllegalStateException> onDenied) {
        if (started) return;
        try {
            started = request.start();
        } catch (IllegalStateException denied) {
            onDenied.accept(denied);
        }
    }
}
