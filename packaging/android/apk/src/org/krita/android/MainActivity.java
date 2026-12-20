/*
 * This file is part of the KDE project
 * SPDX-FileCopyrightText: 2019 Sharaf Zaman <sharafzaz121@gmail.com>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

package org.krita.android;

import android.annotation.SuppressLint;
import android.app.Activity;
import android.app.ActivityManager;
import android.app.AlertDialog;
import android.app.ApplicationExitInfo;
import android.app.ForegroundServiceStartNotAllowedException;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.ViewConfiguration;
import android.widget.Toast;

import androidx.annotation.RequiresApi;

import java.util.List;

import org.krita.R;
import org.libsdl.app.SDLAudioManager;
import org.qtproject.qt5.android.QtNative;
import org.qtproject.qt5.android.bindings.QtActivity;

import java.util.function.BiConsumer;
import java.util.function.Consumer;

public class MainActivity extends QtActivity {

    private static final String TAG = "krita.MainActivity";
    private static boolean applicationLoaded = false;
    private static String applicationLoadingText = "";
    private boolean haveLibsLoaded = false;
    private final DocumentSaverStartup saverStartup = new DocumentSaverStartup();
    private boolean initialFullscreenRequested;
    private boolean inFullScreen = false;
    private DonationDialog mDonationDialog = null;

    @Override
    @SuppressLint("MissingSuperCall")
    public void onCreate(Bundle savedInstanceState) {
        super.QT_ANDROID_DEFAULT_THEME = "DefaultTheme";
        FlowBackup.beforeQt(this);
        FlowStylusSupport.initialize(this);

        // we have to do this before loading main()
        Intent i = getIntent();
        String uri = getUri(i);
        if (uri != null) {
            // this will be passed as a command line argument to main()
            i.putExtra("applicationArguments", uri);
        }

        SDLAudioManager.initialize();
        SDLAudioManager.setContext(this);
        SDLAudioManager.nativeSetupJNI();

        super.onCreate(savedInstanceState);
        Log.i(TAG, "TouchSlop: " + ViewConfiguration.get(this).getScaledTouchSlop());
        Log.i(TAG, "LibsLoaded");
        haveLibsLoaded = true;

        DonationHelper.getInstance();
        DonationProduct.initAllProducts(this);
    }

    @Override
    public void onActivityResult(int code, int status, Intent data) {
        if (!FlowBackup.result(this, code, status, data))
            super.onActivityResult(code, status, data);
    }

    @Override
    public void onStart() {
        super.onStart();

        if (!initialFullscreenRequested) {
            initialFullscreenRequested = true;
            trySetFullScreen(true);
        }
        warmUpDocumentSaver();
    }

    @Override
    public void onResume() {
        super.onResume();
        // On Android 11 a locked launch can reach onStart while still in the background.
        warmUpDocumentSaver();
    }

    private void warmUpDocumentSaver() {
        saverStartup.ensureStarted(
                () -> startService(new Intent(this, DocumentSaverService.class)) != null,
                denied -> Log.w(TAG, "Document saver startup deferred until foreground", denied));
    }

    @Override
    protected void onNewIntent (Intent intent) {
        String uri = getUri(intent);
        if (uri != null) {
            JNIWrappers.openFileFromIntent(uri);
        }

        super.onNewIntent(intent);
    }

    // Called synchronously by Krita while the picker grant and temporary directory are valid.
    public String stageFlowResource(String source, String directory) {
        Uri uri = Uri.parse(source);
        if (!"content".equals(uri.getScheme())) return null;
        android.content.ContentResolver resolver = getContentResolver();
        String name = null;
        long size = -1;
        try (android.database.Cursor cursor = resolver.query(uri, new String[]{
                android.provider.OpenableColumns.DISPLAY_NAME, android.provider.OpenableColumns.SIZE},
                null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) {
                int n = cursor.getColumnIndex(android.provider.OpenableColumns.DISPLAY_NAME);
                int s = cursor.getColumnIndex(android.provider.OpenableColumns.SIZE);
                if (n >= 0) name = cursor.getString(n);
                if (s >= 0 && !cursor.isNull(s)) size = cursor.getLong(s);
            }
        } catch (RuntimeException unavailable) {
            Log.w(TAG, "Resource provider did not supply metadata");
        }
        if (name == null || name.isEmpty()) {
            name = uri.getLastPathSegment();
            if (name != null) name = name.substring(name.lastIndexOf('/') + 1);
        }
        try (java.io.InputStream input = resolver.openInputStream(uri)) {
            return FlowResourceFile.copy(input, new java.io.File(directory), name, size);
        } catch (java.io.IOException | RuntimeException error) {
            Log.w(TAG, "Resource could not be staged: " + error.getClass().getSimpleName());
            return null;
        }
    }

    private String getUri(Intent intent) {
        if (intent != null) {
            Uri fileUri = intent.getData();
            if (fileUri != null) {
                return fileUri.toString();
            }
        }
        return null;
    }

    @Override
    public void onPause() {
        super.onPause();
        // onPause() _is_ called when the app starts. If the native lib
        // isn't loaded, it crashes.
        if (haveLibsLoaded) {
            synchronized(this) {
                startServiceGeneric(DocumentSaverService.START_SAVING);
            }
        }
    }

    void startServiceGeneric(final String action) {
        Intent intent = new Intent(this, DocumentSaverService.class);
        intent.putExtra(action, true);
        try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
                startForegroundServiceS(intent);
            } else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                startForegroundService(intent);
            } else {
                startService(intent);
            }
        } catch (IllegalStateException denied) {
            Log.w(TAG, "Document saver request rejected for " + action, denied);
        }
    }

    @RequiresApi(api = Build.VERSION_CODES.S)
    void startForegroundServiceS(Intent intent) {
        try {
            startForegroundService(intent);
        } catch (ForegroundServiceStartNotAllowedException denied) {
            // A running saver may still accept a regular request. The caller handles rejection.
            Log.w(TAG, "Trying background document saver", denied);
            startService(intent);
        }
    }

    @Override
    public void onDestroy() {
        // Docs say: this method will not be called if the activity's hosting process
        // is killed. This means, for us that the service has been stopped.

        Log.i(TAG, "[onDestroy]");
        startServiceGeneric(DocumentSaverService.KILL_PROCESS);

        super.onDestroy();
    }

    @Override
    public boolean onKeyUp(final int keyCode, final KeyEvent event) {
        if (keyCode == KeyEvent.KEYCODE_BACK) {
            if (!JNIWrappers.hasMainWindowLoaded()) {
                // back button was pressed during splash screen, letting this
                // propagate leaves native side in an undefined state. So, it's
                // best we finish the activity here.
                finish();
            }
        }

        return super.onKeyUp(keyCode, event);
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent event) {
        // Some Android pens report their barrel buttons as generic pointer
        // events. Leave ordinary contact strokes and mouse buttons to Qt.
        if (haveLibsLoaded && FlowStylusSupport.isStylusEvent(event)
                && (event.getActionButton() == MotionEvent.BUTTON_STYLUS_PRIMARY
                    || event.getActionButton() == MotionEvent.BUTTON_STYLUS_SECONDARY
                    || event.getActionButton() == MotionEvent.BUTTON_TERTIARY)) {
            final int action = event.getActionMasked();
            if (action == MotionEvent.ACTION_BUTTON_PRESS) {
                Log.i(TAG, "Flow stylus barrel button pressed: " + event.getActionButton());
                FlowStylusSupport.handleEraserButton(event.getDevice());
                return true;
            }
            if (action == MotionEvent.ACTION_BUTTON_RELEASE) return true;
        }
        return super.dispatchGenericMotionEvent(event);
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        // OPPO/OnePlus pens can expose the barrel button as F21 instead of a
        // MotionEvent button. Consume both edges so Qt cannot also translate
        // the same press to a middle click.
        if (haveLibsLoaded && event.getKeyCode() == KeyEvent.KEYCODE_F21
                && FlowStylusSupport.isStylusDevice(event.getDevice())) {
            if (event.getAction() == KeyEvent.ACTION_DOWN && event.getRepeatCount() == 0) {
                Log.i(TAG, "Flow stylus F21 button pressed");
                FlowStylusSupport.handleEraserButton(event.getDevice());
            }
            return true;
        }
        return super.dispatchKeyEvent(event);
    }

    @Override
    public boolean onGenericMotionEvent(MotionEvent event) {
        // We manually pass these events to the QPA Android because,
        // android doesn't send events of type other than SOURCE_CLASS_POINTER
        // to the view which was just tapped. So, this view will never get to
        // QtSurface, because it doesn't claim focus.
        if (event.isFromSource(InputDevice.SOURCE_TOUCHPAD)) {
            return QtNative.getInputEventDispatcher().sendGenericMotionEvent(event, event.getDeviceId());
        }
        return super.onGenericMotionEvent(event);
    }

    public void onUserInteraction() {
    }

    public void copyAssets() {
        new ConfigsManager(this).handleAssets();
    }

    public boolean isInFullScreen() {
        return inFullScreen;
    }

    public void setFullScreenOnUiThread(boolean fullScreen) {
        if (fullScreen != inFullScreen) {
            runOnUiThread(() -> trySetFullScreen(fullScreen));
        }
    }

    private void trySetFullScreen(boolean fullScreen) {
        try {
            setFullScreen(fullScreen);
            inFullScreen = fullScreen;
        } catch (Exception | UnsatisfiedLinkError e) {
            Log.e(TAG, "Failed to set fullscreen " + fullScreen, e);
        }
    }

    public static int getLongPressTimeout() {
        try {
            return ViewConfiguration.get(QtNative.activity()).getLongPressTimeout();
        } catch (Exception|UnsatisfiedLinkError e) {
            Log.e(TAG, "Exception getting long press timeout", e);
            return 500;
        }
    }

    public static boolean looksLikeXiaomiDevice() {
        return containsXiaomi(Build.BRAND) || containsXiaomi(Build.MANUFACTURER);
    }

    private static boolean containsXiaomi(String s) {
        if (s == null) return false;
        String name = s.toLowerCase(java.util.Locale.ROOT);
        return name.contains("xiaomi") || name.contains("poco") || name.contains("redmi");
    }

    public ApplicationExitInfo getLastApplicationExitInfo() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            try {
                ActivityManager activityManager = getSystemService(ActivityManager.class);
                if (activityManager != null) {
                    List<ApplicationExitInfo> exitReasons =
                        activityManager.getHistoricalProcessExitReasons(null, 0, 1);
                    if (exitReasons != null && !exitReasons.isEmpty()) {
                        return exitReasons.get(0);
                    }
                }
            } catch (Exception e) {
                Log.e(TAG, "Exception getting last application exit info", e);
            }
        }
        return null;
    }

    public static boolean isLowMemoryKillReportSupported() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            try {
                return ActivityManager.isLowMemoryKillReportSupported();
            } catch (Exception e) {
                Log.e(TAG, "Exception getting low memory kill report support", e);
            }
        }
        return false;
    }

    @SuppressWarnings("unused")
    public static void manageSubscriptions() {
        manageSubscription(null);
    }

    @SuppressWarnings("unused")
    public static void manageSubscription(String productId) {
        doWithMainActivity((MainActivity activity) -> {
            activity.runOnUiThread(() -> {
                try {
                    String packageName = activity.getApplicationContext().getPackageName();
                    String uri = "https://play.google.com/store/account/subscriptions?package=" + Uri.encode(packageName)
                            + (productId == null ? "" : "&sku=" + Uri.encode(productId));
                    activity.startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(uri)));
                } catch (Exception e) {
                    Log.e(TAG, "Failed to open subscription management", e);
                    Toast.makeText(QtNative.getContext(), R.string.something_wrong, Toast.LENGTH_LONG).show();
                }
            });
        });
    }

    @SuppressWarnings("unused")
    public static void showDonationDialog(boolean splash, byte[] splashBytes, String splashArtist, String splashVersion) {
        Log.d(TAG, "showDonationDialog");
        try {
            Activity activity = QtNative.activity();
            if (activity instanceof MainActivity) {
                ((MainActivity) activity).showDonationDialogInternal(splash, splashBytes, splashArtist, splashVersion);
            } else {
                Log.e(TAG, "showDonationDialog: QtNative.activity() is not a Krita MainActivity");
            }
        } catch (Exception e) {
            Log.e(TAG, "Exception dispatching donation dialog", e);
        }
    }

    private void showDonationDialogInternal(boolean splash, byte[] splashBytes, String splashArtist, String splashVersion) {
        QtNative.activity().runOnUiThread(() -> {
            if (mDonationDialog == null) {
                try {
                    mDonationDialog = new DonationDialog(MainActivity.this, splash);
                    updateDonationDialog();
                    AlertDialog alertDialog = mDonationDialog.getAlertDialog();
                    alertDialog.setOnDismissListener(dialogInterface -> {
                        if (splash) {
                            JNIWrappers.onSplashDialogDismissed();
                        }
                        if (mDonationDialog != null) {
                            if (dialogInterface == mDonationDialog.getAlertDialog()) {
                                Log.d(TAG, "Donation dialog dismissed, clearing");
                                mDonationDialog = null;
                            } else {
                                Log.w(TAG, "Unknown donation dialog dismissed, not clearing it");
                            }
                        }
                    });
                    alertDialog.show();

                    if (splash) {
                        Bitmap bitmap = loadSplashImageBitmap(splashBytes);
                        if (bitmap != null) {
                            mDonationDialog.setSplashContents(bitmap, combineSplashText(splashArtist, splashVersion));
                        }
                    }

                    updateDonationDialogProductsInternal(mDonationDialog);
                } catch (Exception e) {
                    Log.e(TAG, "Exception showing donation dialog", e);
                }
            } else {
                Log.w(TAG, "Donation dialog requested while already shown");
            }
        });
    }

    private static Bitmap loadSplashImageBitmap(byte[] splashBytes) {
        if (splashBytes == null || splashBytes.length == 0) {
            Log.d(TAG, "No splash image data given");
            return null;
        }

        Bitmap bitmap;
        try {
            Log.d(TAG, "Loading splash image bitmap");
            bitmap = BitmapFactory.decodeByteArray(splashBytes, 0, splashBytes.length);
        } catch (Exception e) {
            Log.d(TAG, "Exception loading splash image bitmap", e);
            return null;
        }

        if (bitmap == null) {
            Log.w(TAG, "Null splash image bitmap loaded");
            return null;
        }

        Log.d(TAG, "Loaded splash image bitmap");
        return bitmap;
    }

    private static String combineSplashText(String splashArtist, String splashVersion) {
        boolean haveArtist = splashArtist != null && !splashArtist.isEmpty();
        boolean haveVersion = splashVersion != null && !splashVersion.isEmpty();
        if (haveArtist) {
            if (haveVersion) {
                return splashVersion + "\n" + splashArtist;
            } else {
                return splashArtist;
            }
        } else if (haveVersion) {
            return splashVersion;
        } else {
            return "";
        }
    }

    @SuppressWarnings("unused")
    public static void setLoaded(boolean loaded) {
        Log.d(TAG, "setLoaded " + loaded);
        applicationLoaded = loaded;
        updateDonationDialog();
    }

    @SuppressWarnings("unused")
    public static void setLoadingText(String loadingText) {
        Log.d(TAG, "setLoadingText " + loadingText);
        applicationLoadingText = loadingText;
        updateDonationDialog();
    }

    private static void updateDonationDialog() {
        doWithDonationDialog((MainActivity activity, DonationDialog dlg) -> {
            if (dlg.isSplash()) {
                dlg.setLoading(!applicationLoaded);
                dlg.setLoadingText(activity.getLoadingText());
            } else {
                dlg.showProductListPage();
                dlg.setLoading(false);
            }
        });
    }

    private String getLoadingText() {
        if (applicationLoaded) {
            return getString(R.string.donation_dialog_loaded);
        } else if (applicationLoadingText == null || applicationLoadingText.isEmpty()) {
            return getString(R.string.donation_dialog_loading);
        } else {
            return applicationLoadingText;
        }
    }

    public static void showPurchaseConfirmation() {
        JNIWrappers.showDonationManagementDialog();
        doWithDonationDialog((MainActivity activity, DonationDialog dlg) -> {
            dlg.showPurchaseConfirmationPage();
        });
    }

    public static void doWithDonationDialog(BiConsumer<MainActivity, DonationDialog> consumer) {
        doWithMainActivity((MainActivity activity) -> {
            activity.doWithDonationDialogInternal(consumer);
        });
    }

    private void doWithDonationDialogInternal(BiConsumer<MainActivity, DonationDialog> consumer) {
        if (mDonationDialog == null) {
            Log.d(TAG, "Donation dialog not set, not updating it");
        } else {
            QtNative.activity().runOnUiThread(() -> {
                if (mDonationDialog == null) {
                    Log.d(TAG, "Donation dialog not set on UI thread, not updating it");
                } else {
                    consumer.accept(this, mDonationDialog);
                }
            });
        }
    }

    public static void doWithMainActivity(Consumer<MainActivity> consumer) {
        try {
            Activity activity = QtNative.activity();
            if (activity instanceof MainActivity) {
                consumer.accept(((MainActivity) activity));
            } else {
                Log.e(TAG, "doWithMainActivity: QtNative.activity() is not a Krita MainActivity");
            }
        } catch (Exception e) {
            Log.e(TAG, "Exception in doWithMainActivity", e);
        }
    }

    public static void updateDonationDialogProducts() {
        doWithDonationDialog(MainActivity::updateDonationDialogProductsInternal);
    }

    private void updateDonationDialogProductsInternal(DonationDialog dlg) {
        DonationHelper donationHelper = DonationHelper.getInstance();
        dlg.setProductDetails(
                donationHelper.isReady() ? donationHelper.getProductDetails() : null,
                donationHelper.isAnyProductsOwned());
    }

    public void showScalingDialog(double currentScale, double defaultScale, boolean showOnStartup, boolean canShowOnStartup) {
        QtNative.activity().runOnUiThread(() -> {
            ScalingDialog scalingDialog = new ScalingDialog(this, currentScale, defaultScale, showOnStartup, canShowOnStartup);
            scalingDialog.show();
        });
    }
}
