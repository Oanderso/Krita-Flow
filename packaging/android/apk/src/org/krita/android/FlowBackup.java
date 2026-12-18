// SPDX-License-Identifier: GPL-2.0-or-later
package org.krita.android;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.net.Uri;
import android.widget.Toast;
import java.io.*;
import java.util.concurrent.Executors;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.atomic.AtomicBoolean;
import org.qtproject.qt5.android.QtNative;

public final class FlowBackup {
    private static final int SAVE=26341, LOAD=26342;
    private static final ExecutorService worker=Executors.newSingleThreadExecutor();
    private static final AtomicBoolean busy=new AtomicBoolean();
    private static boolean started;
    private static SharedPreferences prefs(Context c) {
        return c.getSharedPreferences("FlowBackup",Context.MODE_PRIVATE);
    }
    private static File work(Context c) { return new File(c.getNoBackupFilesDir(),"flow-restore"); }
    private static FlowArchive archive(Context c) throws IOException {
        SharedPreferences p=prefs(c);
        File[] roots=new File[3];
        String[] names={"config","data","settings"};
        for(int i=0;i<3;i++) {
            String path=p.getString(names[i],"");
            if(!path.startsWith("/")) throw new IOException("Use the default Android resource folder first.");
            roots[i]=new File(path).getCanonicalFile();
            boolean ok=roots[i].getPath().startsWith(c.getApplicationInfo().dataDir+"/");
            for(File ext:c.getExternalFilesDirs(null)) {
                if(ext!=null && (ext.getCanonicalFile().equals(roots[i]) ||
                        roots[i].getPath().startsWith(ext.getCanonicalPath()+"/"))) ok=true;
            }
            if(!ok) throw new IOException("This backup requires app-owned settings and resource folders.");
        }
        return new FlowArchive(roots[0],roots[1],roots[2]);
    }
    private static void notifyUser(Activity a,String text) {
        a.runOnUiThread(()->Toast.makeText(a,text,Toast.LENGTH_LONG).show());
    }
    public static void start(boolean importing,boolean brushes,String config,String data,String settings) {
        Activity a=QtNative.activity();
        if(a==null) return;
        a.runOnUiThread(()->{
            if(!busy.compareAndSet(false,true)) { notifyUser(a,"Backup already in progress"); return; }
            try {
                if(new File(work(a),"ready").exists()) throw new IOException("Restart to finish your pending restore.");
                prefs(a).edit().putString("config",config).putString("data",data)
                    .putString("settings",settings).putBoolean("brushes",brushes).apply();
                archive(a);
                Intent intent=new Intent(importing?Intent.ACTION_OPEN_DOCUMENT:Intent.ACTION_CREATE_DOCUMENT);
                intent.addCategory(Intent.CATEGORY_OPENABLE);
                intent.setType(importing?"*/*":"application/zip");
                if(!importing) intent.putExtra(Intent.EXTRA_TITLE,"Krita-Flow-"+System.currentTimeMillis()+".zip");
                a.startActivityForResult(intent,importing?LOAD:SAVE);
            } catch(Exception ex) { busy.set(false); notifyUser(a,ex.getMessage()); }
        });
    }
    static boolean result(Activity a,int code,int status,Intent result) {
        if(code!=LOAD && code!=SAVE) return false;
        Uri uri=result==null?null:result.getData();
        if(status!=Activity.RESULT_OK || uri==null) { busy.set(false); return true; }
        Runnable run=()->worker.execute(()->{
            try {
                FlowArchive archive=archive(a);
                int count;
                if(code==SAVE) {
                    try(OutputStream out=a.getContentResolver().openOutputStream(uri,"wt")) {
                        if(out==null) throw new IOException("Cannot write backup");
                        count=archive.exportTo(out,prefs(a).getBoolean("brushes",false));
                    }
                    notifyUser(a,"Backup saved ("+count+" files)");
                } else {
                    try(InputStream in=a.getContentResolver().openInputStream(uri)) {
                        if(in==null) throw new IOException("Cannot read backup");
                        count=archive.stage(in,work(a));
                    }
                    a.runOnUiThread(()->{
                        if(!a.isFinishing() && !a.isDestroyed())
                            new AlertDialog.Builder(a).setTitle("Restore ready")
                               .setMessage("Validated "+count+" files. Save your drawings, close Krita Flow completely and reopen it. If necessary use Android Settings → Apps → Krita Flow → Force stop after saving.")
                               .setPositiveButton("OK",null).show();
                    });
                }
            } catch(Exception ex) { notifyUser(a,"Backup error: "+ex.getMessage()); }
            finally { busy.set(false); }
        });
        if(code==LOAD) {
            new AlertDialog.Builder(a).setTitle("Restore settings on next launch?")
                .setMessage("Only use a trusted backup. Matching settings and resources will be replaced. Other files stay in place. Export your current settings first if needed.")
                .setPositiveButton("Restore",(d,w)->run.run())
                .setNegativeButton("Cancel",(d,w)->busy.set(false))
                .setOnCancelListener(d->busy.set(false)).show();
        } else run.run();
        return true;
    }
    static synchronized void beforeQt(Activity a) {
        if(started) return;
        started=true;
        if(!new File(work(a),"ready").isDirectory()) return;
        try {
            if(archive(a).apply(work(a))) notifyUser(a,"Krita Flow settings restored");
        } catch(Exception ex) { notifyUser(a,"Restore failed: "+ex.getMessage()); }
    }
}
