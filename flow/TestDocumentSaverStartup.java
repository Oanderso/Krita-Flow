// SPDX-License-Identifier: GPL-2.0-or-later
package org.krita.android;

public class TestDocumentSaverStartup {
    public static void main(String[] args) {
        for (int failures = 0; failures <= 10; ++failures) {
            DocumentSaverStartup startup = new DocumentSaverStartup();
            int[] calls = {0};
            int[] denials = {0};
            final int limit = failures;
            for (int i = 0; i < 30; ++i) {
                startup.ensureStarted(() -> {
                    if (++calls[0] > limit) return true;
                    if (calls[0] % 2 == 0) return false;
                    throw new IllegalStateException("background start denied");
                }, error -> denials[0]++);
            }
            if (calls[0] != failures + 1 || denials[0] != (failures + 1) / 2) {
                throw new AssertionError("Unexpected retry count for " + failures + " failures");
            }
        }
        System.out.println("Document saver denial, retry and duplicate suppression passed");
    }
}
