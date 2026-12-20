// SPDX-License-Identifier: GPL-2.0-or-later
package org.krita.android;
import java.io.*;
import java.nio.file.*;
import java.util.Arrays;

public class TestResourceFile {
    public static void main(String[] args) throws Exception {
        Path dir = Files.createTempDirectory("flow-test");
        try {
            for (String input : args) {
                Path source = Paths.get(input);
                byte[] expected = Files.readAllBytes(source);
                String name = source.getFileName().toString();
                File staged = new File(FlowResourceFile.copy(new ByteArrayInputStream(expected),
                        dir.toFile(), name, expected.length));
                if (!Arrays.equals(expected, Files.readAllBytes(staged.toPath()))) throw new AssertionError(name);
                Files.delete(staged.toPath());
            }
            for (String bad : new String[]{"../bad.kpp", "/evil", "..", "bad\\file", ""}) {
                try {
                    FlowResourceFile.copy(new ByteArrayInputStream(new byte[]{1}),dir.toFile(),bad,1);
                    throw new AssertionError(bad);
                } catch (IOException expected) {}
            }
            try {
                FlowResourceFile.copy(new ByteArrayInputStream(new byte[]{1}),dir.toFile(),"short.bundle",100);
                throw new AssertionError();
            } catch (IOException expected) {}
            File file = new File(FlowResourceFile.copy(new ByteArrayInputStream(new byte[]{1}),
                    dir.toFile(),"Brush.BUNDLE (2)",-1));
            if (!file.getName().equals("Brush (2).bundle")) throw new AssertionError(file);
            Files.delete(file.toPath());
        } finally { Files.delete(dir); }
        System.out.println("Resource stream staging, duplicate suffix, traversal and truncation checks passed");
    }
}
