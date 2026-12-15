/*
 * This file is part of the KDE project
 * SPDX-FileCopyrightText: 2026 Krita Flow contributors
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

package org.krita.android;

import android.content.Context;
import android.content.SharedPreferences;
import android.os.Build;
import android.os.SystemClock;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;
import android.util.Log;
import android.view.InputDevice;
import android.view.MotionEvent;

import java.util.Locale;

/** Android-only bridge for stylus button and input-device haptic behavior. */
public final class FlowStylusSupport {
    private static final String TAG = "krita.FlowStylus";
    private static final String PREFS = "krita_flow_stylus";
    private static final String PREF_HAPTIC_STRENGTH = "haptic_strength";
    private static final int DEFAULT_HAPTIC_STRENGTH = 50;
    private static final long BUTTON_DEBOUNCE_MS = 150L;

    private static Context applicationContext;
    private static int hapticStrength = DEFAULT_HAPTIC_STRENGTH;
    private static long lastButtonPressMs = Long.MIN_VALUE;

    private FlowStylusSupport() {}

    public static synchronized void initialize(Context context) {
        applicationContext = context.getApplicationContext();
        SharedPreferences preferences = applicationContext.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
        hapticStrength = clampStrength(preferences.getInt(PREF_HAPTIC_STRENGTH,
                DEFAULT_HAPTIC_STRENGTH));
    }

    /** Called from the native preferences code and during application startup. */
    public static synchronized void setHapticStrength(int strength) {
        hapticStrength = clampStrength(strength);
        if (applicationContext != null) {
            applicationContext.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
                    .edit().putInt(PREF_HAPTIC_STRENGTH, hapticStrength).apply();
        }
    }

    public static boolean isStylusEvent(MotionEvent event) {
        if (event == null) return false;
        if (event.isFromSource(InputDevice.SOURCE_STYLUS)
                || event.isFromSource(InputDevice.SOURCE_BLUETOOTH_STYLUS)) {
            return true;
        }
        for (int i = 0; i < event.getPointerCount(); ++i) {
            int type = event.getToolType(i);
            if (type == MotionEvent.TOOL_TYPE_STYLUS || type == MotionEvent.TOOL_TYPE_ERASER) {
                return true;
            }
        }
        return isStylusDevice(event.getDevice());
    }

    public static boolean isStylusDevice(InputDevice device) {
        if (device == null) return false;
        if (device.supportsSource(InputDevice.SOURCE_STYLUS)
                || device.supportsSource(InputDevice.SOURCE_BLUETOOTH_STYLUS)) {
            return true;
        }

        // Some vendor firmware reports the pen button as a keyboard-only F21
        // device. Keep this fallback deliberately narrow to known pen names.
        String name = device.getName();
        if (name == null) return false;
        name = name.toLowerCase(Locale.ROOT);
        return name.contains("stylus") || name.contains("pen")
                || name.contains("oppo pencil") || name.contains("oppo pen")
                || name.contains("oneplus stylo");
    }

    public static synchronized void handleEraserButton(InputDevice device) {
        long now = SystemClock.elapsedRealtime();
        if (lastButtonPressMs != Long.MIN_VALUE && now - lastButtonPressMs < BUTTON_DEBOUNCE_MS) {
            return;
        }
        lastButtonPressMs = now;
        JNIWrappers.toggleFlowEraser();
        vibrateStylus(device);
    }

    private static void vibrateStylus(InputDevice device) {
        final int strength;
        synchronized (FlowStylusSupport.class) {
            strength = hapticStrength;
        }
        if (strength <= 0 || device == null) return;

        Vibrator vibrator;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            VibratorManager manager = device.getVibratorManager();
            vibrator = manager != null ? manager.getDefaultVibrator() : null;
        } else {
            vibrator = device.getVibrator();
        }

        // Never fall back to the system vibrator: feedback should come from
        // the pen, not unexpectedly from the tablet body.
        if (vibrator == null || !vibrator.hasVibrator()) {
            Log.d(TAG, "Stylus input device does not expose a vibrator");
            return;
        }

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            if (vibrator.hasAmplitudeControl()) {
                int amplitude = 1 + Math.round(254.0f * strength / 100.0f);
                vibrator.vibrate(VibrationEffect.createOneShot(10L, amplitude));
            } else {
                vibrator.vibrate(VibrationEffect.createOneShot(durationForStrength(strength),
                        VibrationEffect.DEFAULT_AMPLITUDE));
            }
        } else {
            vibrator.vibrate(durationForStrength(strength));
        }
    }

    private static int clampStrength(int strength) {
        return Math.max(0, Math.min(100, strength));
    }

    private static long durationForStrength(int strength) {
        return 4L + Math.round(18.0f * clampStrength(strength) / 100.0f);
    }
}
