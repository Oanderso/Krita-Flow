// SPDX-License-Identifier: GPL-2.0-or-later
package org.krita.android;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.Locale;

/** Give a single document stream a seekable file with the provider's real suffix. */
final class FlowResourceFile {
    static String copy(InputStream input, File directory, String name, long expected) throws IOException {
        if (input == null || name == null || name.isEmpty() || name.equals(".") || name.equals("..")
                || name.indexOf('/') >= 0 || name.indexOf('\\') >= 0 || name.indexOf(0) >= 0) {
            throw new IOException("Invalid resource name or stream");
        }
        // Some Android providers put duplicate counters after the extension.
        name = name.replaceFirst("(?i)([.][a-z0-9]+) [(]([0-9]+)[)]$", " ($2)$1");
        int dot = name.lastIndexOf('.');
        if (dot > 0) name = name.substring(0,dot) + name.substring(dot).toLowerCase(Locale.ROOT);
        File file = new File(directory, name);
        if (!file.createNewFile()) throw new IOException("Duplicate staging path");
        try (FileOutputStream output = new FileOutputStream(file)) {
            byte[] buffer = new byte[65536];
            long total = 0;
            int count;
            while ((count = input.read(buffer)) > 0) {
                output.write(buffer, 0, count);
                total += count;
            }
            if (total == 0 || (expected > 0 && total != expected))
                throw new IOException("Incomplete resource");
        } catch (IOException ex) {
            file.delete();
            throw ex;
        }
        return file.getAbsolutePath();
    }
}
