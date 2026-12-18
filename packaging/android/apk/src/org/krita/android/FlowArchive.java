// SPDX-License-Identifier: GPL-2.0-or-later
package org.krita.android;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.zip.*;

/** Plain Java so CI exercises exactly the archive code used by the tablet. */
final class FlowArchive {
    private static final long LIMIT = 2L << 30;
    private static final int COUNT = 30000;
    private static final String FORMAT = "{\"format\":\"Krita Flow\",\"version\":1,\"brushes\":";
    private static final Set<String> CONFIG = new HashSet<>(Arrays.asList(
        "kritarc","kritadisplayrc","kritashortcutsrc","kritaopenglrc","kritaanimationrc",
        "kritaplugintoolsrc","kritaresourcebundlesrc","kritacanvasprofile","klanguageoverridesrc",
        "krita.conf","krita.ini","kritarc.local","kritacolorselectorrc","kglobalshortcutsrc"));
    private static final Set<String> RESOURCES = new HashSet<>(Arrays.asList(
        "input","shortcuts","workspaces","palettes","windowlayouts","paintoppresets",
        "brushes","patterns","gradients","gamutmasks","tasksets","symbols","bundles",
        "preset_icons","color-schemes","profiles","actions","tags","expressions","brushpresets"));
    final File config, data, settings;
    FlowArchive(File config, File data, File settings) {
        this.config = config;
        this.data = data;
        this.settings = settings;
    }

    static boolean allowed(String name, boolean brushes) {
        if (name.length()>512 || name.contains("\\") || name.contains(":") || name.contains("//")
            || name.startsWith("/") || name.endsWith("/") || name.indexOf(0)>=0) return false;
        String[] parts = name.split("/");
        if (parts.length>12) return false;
        for (String part : parts) if (part.startsWith(".") || part.trim().isEmpty()) return false;
        if (name.equals("qt/flow.conf")) return true;
        if (parts.length<2) return false;
        String path = name.substring(name.indexOf('/')+1).toLowerCase(Locale.ROOT);
        if (parts[0].equals("config")) return CONFIG.contains(path)
            || (parts.length==2 && path.matches("krita[a-z0-9_-]*rc"))
            || (parts[1].equals("shortcuts") && path.endsWith(".shortcuts"));
        if (!parts[0].equals("data")) return false;
        if (parts.length==2) return CONFIG.contains(path) ||
            (brushes && path.matches(".+\\.(bundle|abr|asl)"));
        if (!RESOURCES.contains(parts[1])) return false;
        if (path.endsWith(".tag")) return true;
        if (path.matches("(input|shortcuts|workspaces|windowlayouts|palettes|gradients|gamutmasks|tasksets|color-schemes|profiles)/.+\\.(profile|shortcuts|kws|kwl|kpl|gpl|pal|aco|ase|ggr|svg|kgm|kts|colors|icc|icm|xml)")) return true;
        return brushes && path.matches(".+\\.(kpp|gbr|gih|abr|asl|pat|png|jpg|jpeg|svg|bundle|webp|kbr|bmp)");
    }

    private static void require(boolean condition, String error) throws IOException {
        if (!condition) throw new IOException(error);
    }
    static File child(File root, String path) throws IOException {
        File f = new File(root,path);
        require(f.getCanonicalPath().equals(new File(root.getCanonicalFile(),path).getAbsolutePath()),
                "Unsafe link or path");
        return f;
    }
    private File target(String key) throws IOException {
        require(allowed(key,true),"Unexpected entry");
        if (key.startsWith("qt/")) return settings;
        return child(key.startsWith("data/") ? data : config,key.substring(key.indexOf('/')+1));
    }
    private static void mkdir(File f) throws IOException {
        require(f.isDirectory() || f.mkdirs(),"Cannot create backup folder");
    }
    private static long copy(InputStream in, OutputStream out, long remaining) throws IOException {
        byte[] buf = new byte[32768];
        int n;
        while ((n=in.read(buf))!=-1) {
            remaining -= n;
            require(remaining>=0,"Backup exceeds size limit");
            out.write(buf,0,n);
        }
        return remaining;
    }
    private void collect(File root, String key, boolean brushes, Map<String,File> entries) throws IOException {
        if (!root.exists()) return;
        File[] list = root.listFiles();
        require(list!=null,"Unable to read settings or resources");
        for (File file : list) {
            String path = key+"/"+file.getName();
            if (file.getName().startsWith(".") || !file.getCanonicalFile().equals(file.getAbsoluteFile())) continue;
            if (file.isDirectory()) {
                if (key.equals("data") && !RESOURCES.contains(file.getName())) continue;
                if (key.equals("config") && !file.getName().equals("shortcuts")) continue;
                if (path.split("/").length<12) collect(file,path,brushes,entries);
            } else if (file.isFile() && allowed(path,brushes) && !file.equals(settings)) {
                entries.put(path,file);
                require(entries.size()<COUNT,"Too many resources");
            }
        }
    }

    int exportTo(OutputStream dest, boolean brushes) throws IOException {
        Map<String,File> entries = new TreeMap<>();
        collect(config.getCanonicalFile(),"config",brushes,entries);
        collect(data.getCanonicalFile(),"data",brushes,entries);
        if (settings.isFile()) entries.put("qt/flow.conf",settings);
        require(!entries.isEmpty(),"No saved settings found");
        try (ZipOutputStream out = new ZipOutputStream(new BufferedOutputStream(dest))) {
            out.putNextEntry(new ZipEntry("manifest.json"));
            out.write((FORMAT+brushes+"}").getBytes(StandardCharsets.UTF_8));
            out.closeEntry();
            long remaining = LIMIT;
            for (Map.Entry<String,File> e : entries.entrySet()) {
                out.putNextEntry(new ZipEntry(e.getKey()));
                try (InputStream in = new FileInputStream(e.getValue())) {
                    remaining = copy(in,out,remaining);
                }
                out.closeEntry();
            }
            out.putNextEntry(new ZipEntry("complete.txt"));
            out.write(Integer.toString(entries.size()).getBytes(StandardCharsets.US_ASCII));
            out.closeEntry();
        }
        return entries.size();
    }

    static void remove(File file) {
        File[] children = file.listFiles();
        if (children!=null) for (File f : children) remove(f);
        file.delete();
    }
    private static String small(ZipInputStream in) throws IOException {
        ByteArrayOutputStream buffer = new ByteArrayOutputStream();
        copy(in,buffer,256);
        return buffer.toString("UTF-8");
    }
    int stage(InputStream source, File work) throws IOException {
        File ready = new File(work,"ready");
        require(!ready.exists(),"A restore is already pending. Restart first.");
        File temp = new File(work,"extracting");
        remove(temp);
        require(temp.mkdirs(),"Cannot stage backup");
        Set<String> seen = new HashSet<>();
        long remaining = LIMIT;
        try (ZipInputStream in = new ZipInputStream(new BufferedInputStream(source))) {
            ZipEntry first=in.getNextEntry();
            require(first!=null && first.getName().equals("manifest.json"),"Choose a Krita Flow backup");
            String manifest=small(in);
            boolean brushes=manifest.equals(FORMAT+"true}");
            require(brushes || manifest.equals(FORMAT+"false}"),"Unsupported backup version");
            ZipEntry e;
            while ((e=in.getNextEntry())!=null) {
                String name=e.getName();
                if (name.equals("complete.txt")) {
                    require(!seen.isEmpty() && small(in).equals(Integer.toString(seen.size()))
                            && in.getNextEntry()==null,"Incomplete backup");
                    require(temp.renameTo(ready),"Cannot queue restore");
                    return seen.size();
                }
                require(allowed(name,brushes) && seen.add(target(name).getCanonicalPath())
                        && seen.size()<=COUNT,"Invalid or duplicate entry");
                File dest=child(temp,name);
                mkdir(dest.getParentFile());
                try (FileOutputStream out=new FileOutputStream(dest)) {
                    remaining=copy(in,out,remaining);
                }
            }
            throw new IOException("Incomplete backup");
        } finally { remove(temp); }
    }

    private static void install(File from, File to) throws IOException {
        mkdir(to.getParentFile());
        File temp=File.createTempFile(".flow-",".tmp",to.getParentFile());
        try {
            try (InputStream in=new FileInputStream(from); FileOutputStream out=new FileOutputStream(temp)) {
                copy(in,out,LIMIT);
            }
            require(temp.renameTo(to),"Cannot replace "+to.getName());
        } finally { temp.delete(); }
    }
    private static void list(File dir, String prefix, List<String> keys) throws IOException {
        File[] files=dir.listFiles();
        require(files!=null,"Cannot read staged files");
        for (File f:files) {
            if (f.isDirectory()) list(f,prefix+f.getName()+"/",keys);
            else keys.add(prefix+f.getName());
        }
    }

    // Runs before Qt starts. Keep a journal until every file has been replaced.
    boolean apply(File work) throws IOException {
        File ready=new File(work,"ready"), old=new File(work,"originals"), journal=new File(work,"applying");
        if (!ready.isDirectory()) return false;
        List<String> keys=new ArrayList<>();
        list(ready,"",keys);
        if (!journal.exists()) {
            remove(old);
            require(old.mkdirs(),"Cannot prepare restore");
            for (String key:keys) {
                File current=target(key);
                if (current.exists()) install(current,child(old,key));
            }
            require(journal.createNewFile(),"Cannot start restore");
        }
        boolean success=false;
        try {
            for (String key:keys) install(child(ready,key),target(key));
            File done=new File(work,"done");
            remove(done);
            require(ready.renameTo(done),"Cannot finish restore");
            success=true;
        } finally {
            if (!success) {
                for (String key:keys) {
                    File original=child(old,key), current=target(key);
                    if (original.exists()) install(original,current);
                    else if (current.exists()) require(current.delete(),"Cannot roll back restore");
                }
                remove(ready);
            }
            journal.delete();
            remove(old);
            remove(new File(work,"done"));
        }
        return true;
    }
}
