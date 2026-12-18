// SPDX-License-Identifier: GPL-2.0-or-later
import com.android.apksig.ApkSigner;
import com.android.apksig.ApkVerifier;
import java.io.*;
import java.nio.file.*;
import java.nio.file.attribute.PosixFilePermissions;
import java.security.*;
import java.security.cert.X509Certificate;
import java.util.*;
import javax.swing.JOptionPane;
import java.awt.GraphicsEnvironment;

/** Offline, per-owner signing. The build machine never sees the owner's credentials. */
public final class FlowInstaller {
    static void message(String text) {
        System.out.println(text);
        if (!GraphicsEnvironment.isHeadless() && System.console()==null)
            JOptionPane.showMessageDialog(null,text,"Krita Flow",JOptionPane.INFORMATION_MESSAGE);
    }
    public static void main(String[] args) throws Exception {
        try { build(); }
        catch(Exception ex) {
            message("No APK produced. "+ex.getMessage()+"\nDo not delete your signing folder or uninstall Krita Flow.");
            throw ex;
        }
    }
    static void build() throws Exception {
        Path dir=Paths.get(FlowInstaller.class.getProtectionDomain().getCodeSource().getLocation().toURI()).getParent();
        Path source=dir.resolve("Krita-Flow.payload");
        if (!Files.isRegularFile(source)) throw new IOException("Extract the whole ZIP before running.");
        Path home=Paths.get(System.getProperty("user.home"),".krita-flow-signing");
        Path key=home.resolve("flow.p12"), pass=home.resolve("password.txt");
        if (!Files.exists(home)) {
            if (Files.getFileStore(home.getParent()).supportsFileAttributeView("posix"))
                Files.createDirectory(home,PosixFilePermissions.asFileAttribute(PosixFilePermissions.fromString("rwx------")));
            else Files.createDirectory(home);
            byte[] random=new byte[32];
            new SecureRandom().nextBytes(random);
            String secret=Base64.getUrlEncoder().withoutPadding().encodeToString(random);
            Files.writeString(pass,secret,StandardOpenOption.CREATE_NEW);
            String exe=File.separatorChar=='\\'?"keytool.exe":"keytool";
            ProcessBuilder gen=new ProcessBuilder(Paths.get(System.getProperty("java.home"),"bin",exe).toString(),
                "-genkeypair","-keystore",key.toString(),"-storetype","PKCS12","-alias","flow",
                "-keyalg","RSA","-keysize","3072","-validity","15000","-dname","CN=Krita Flow",
                "-storepass:env","FLOW_PASS").inheritIO();
            gen.environment().put("FLOW_PASS",secret);
            if (gen.start().waitFor()!=0) throw new IOException("Key generation failed. Use a full JDK 17 or later.");
        }
        if(!Files.isRegularFile(key)||!Files.isRegularFile(pass))
            throw new IOException("Restore both original signing files in "+home);
        char[] password=Files.readString(pass).trim().toCharArray();
        KeyStore store=KeyStore.getInstance("PKCS12");
        try(InputStream in=Files.newInputStream(key)){ store.load(in,password); }
        PrivateKey privateKey=(PrivateKey)store.getKey("flow",password);
        Arrays.fill(password,'\0');
        X509Certificate cert=(X509Certificate)store.getCertificate("flow");
        ApkSigner.SignerConfig signer=new ApkSigner.SignerConfig.Builder("flow",privateKey,Collections.singletonList(cert)).build();
        Path output=dir.resolve("Krita-Flow-arm64.apk");
        Path temp=Files.createTempFile(dir,"flow-",".apk");
        try {
            new ApkSigner.Builder(Collections.singletonList(signer)).setInputApk(source.toFile())
                .setOutputApk(temp.toFile()).setOtherSignersSignaturesPreserved(false)
                .setV4SigningEnabled(false).build().sign();
            ApkVerifier.Result verified=new ApkVerifier.Builder(temp.toFile()).build().verify();
            if(!verified.isVerified() || !verified.isVerifiedUsingV2Scheme()
                || !verified.getSignerCertificates().equals(Collections.singletonList(cert)))
                throw new IOException("APK signature verification failed");
            Files.move(temp,output,StandardCopyOption.REPLACE_EXISTING);
        } finally { Files.deleteIfExists(temp); }
        message("Ready to install\n"+output+"\n\nKeep a private backup of "+home+
                "\nUse the same computer and account for every update.");
    }
}
