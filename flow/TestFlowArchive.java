// SPDX-License-Identifier: GPL-2.0-or-later
package org.krita.android;
import java.io.*;
import java.nio.file.*;
import java.util.zip.*;

public class TestFlowArchive {
    static void put(File base,String name,String value) throws Exception {
        File f=new File(base,name);
        f.getParentFile().mkdirs();
        Files.write(f.toPath(),value.getBytes("UTF-8"));
    }
    public static void main(String[] args) throws Exception {
        File base=Files.createTempDirectory("flow-test").toFile();
        try {
            File config=new File(base,"config"),data=new File(base,"data"),work=new File(base,"work");
            FlowArchive archive=new FlowArchive(config,data,new File(base,"qt/flow.conf"));
            String[] files={"config/kritarc","config/kritashortcutsrc","data/input/pen.profile",
                            "data/paintoppresets/group.tag","qt/flow.conf","data/shortcuts/pen.shortcuts",
                            "data/workspaces/test.kws","data/paintoppresets/brush.kpp",
                            "data/brushes/tip.gbr","data/pack.bundle"};
            for(String f:files) put(base,f,"original");
            put(base,"data/resourcecache.sqlite","ignore");
            put(base,"data/painting.kra","ignore");
            put(base,"data/pykrita/script.py","ignore");
            for(boolean brushes:new boolean[]{false,true}) {
                ByteArrayOutputStream bytes=new ByteArrayOutputStream();
                int count=archive.exportTo(bytes,brushes);
                if(count!=(brushes?files.length:files.length-3)) throw new AssertionError(count);
                for(String f:files) put(base,f,"edited");
                if(archive.stage(new ByteArrayInputStream(bytes.toByteArray()),work)!=count) throw new AssertionError();
                if(!archive.apply(work) || archive.apply(work)) throw new AssertionError();
                for(int i=0;i<files.length;i++) {
                    String expected=brushes||i<7?"original":"edited";
                    if(!expected.equals(new String(Files.readAllBytes(new File(base,files[i]).toPath()),"UTF-8")))
                        throw new AssertionError(files[i]);
                    put(base,files[i],"original");
                }
                try {
                    archive.stage(new ByteArrayInputStream(bytes.toByteArray(),0,bytes.size()/3),work);
                    throw new AssertionError("Truncated backup accepted");
                } catch(IOException expected) {}
            }
            for(String name:new String[]{"data/../kritarc","config/../../x","data/brushes/foo.so",
                    "/config/kritarc","qt/../x","data/input/../a.profile","data/pykrita/script.py"})
                if(FlowArchive.allowed(name,true)) throw new AssertionError(name);
            System.out.println("Configuration-only and full backups, staged restore and rejection checks passed.");
        } finally { FlowArchive.remove(base); }
    }
}
