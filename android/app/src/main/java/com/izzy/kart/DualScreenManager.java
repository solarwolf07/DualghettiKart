package com.izzy.kart;

import android.app.Activity;
import android.content.Context;
import android.hardware.display.DisplayManager;
import android.util.Log;
import android.view.Display;

/**
 * DualghettiKart: finds a physically separate secondary display (e.g. the bottom screen of the Retroid Pocket
 * Duo) and shows a {@link DualScreenPresentation} on it, which hands its Surface to native code
 * (src/port/duo/DualScreen.cpp). Ported from Dualkinian (our Ship of Harkinian Duo build).
 *
 * Single-screen devices never have a display with {@link Display#FLAG_PRESENTATION}, so this class does
 * nothing on them and native code always reports no secondary display.
 */
public class DualScreenManager {
    private static final String TAG = "DualScreenManager";

    private final Activity activity;
    private final DisplayManager displayManager;
    private DualScreenPresentation presentation;
    private boolean listening;

    private final DisplayManager.DisplayListener displayListener = new DisplayManager.DisplayListener() {
        @Override
        public void onDisplayAdded(int displayId) {
            Display display = displayManager.getDisplay(displayId);
            if (presentation == null && isPresentationDisplay(display)) {
                showPresentation(display);
            }
        }

        @Override
        public void onDisplayRemoved(int displayId) {
            if (presentation != null && presentation.getDisplay() != null
                    && presentation.getDisplay().getDisplayId() == displayId) {
                dismissPresentation();
            }
        }

        @Override
        public void onDisplayChanged(int displayId) {
            // Size changes reach native code through the SurfaceView's own callbacks.
        }
    };

    public DualScreenManager(Activity activity) {
        this.activity = activity;
        this.displayManager = (DisplayManager) activity.getSystemService(Context.DISPLAY_SERVICE);
    }

    private static boolean isPresentationDisplay(Display display) {
        return display != null && (display.getFlags() & Display.FLAG_PRESENTATION) != 0;
    }

    public void start() {
        if (displayManager == null) {
            return;
        }
        if (!listening) {
            displayManager.registerDisplayListener(displayListener, null);
            listening = true;
        }
        if (presentation != null) {
            return;
        }
        for (Display display : displayManager.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION)) {
            if (isPresentationDisplay(display)) {
                showPresentation(display);
                break;
            }
        }
    }

    public void stop() {
        if (displayManager != null && listening) {
            displayManager.unregisterDisplayListener(displayListener);
            listening = false;
        }
        dismissPresentation();
    }

    private void showPresentation(Display display) {
        dismissPresentation();
        try {
            presentation = new DualScreenPresentation(activity, display);
            presentation.show();
            Log.i(TAG, "Bottom screen shown on display " + display.getDisplayId() + " (" + display.getName() + ")");
        } catch (Exception e) {
            Log.w(TAG, "Failed to show the bottom-screen presentation", e);
            presentation = null;
        }
    }

    private void dismissPresentation() {
        if (presentation != null) {
            presentation.dismiss();
            presentation = null;
        }
    }
}
