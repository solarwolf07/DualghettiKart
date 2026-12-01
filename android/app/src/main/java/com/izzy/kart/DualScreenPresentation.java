package com.izzy.kart;

import android.app.Presentation;
import android.content.Context;
import android.os.Bundle;
import android.util.Log;
import android.view.Display;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.ViewGroup;
import android.view.WindowManager;

/**
 * DualghettiKart: hosts a full-screen {@link SurfaceView} on the secondary display and forwards its Surface
 * lifecycle to native code, which draws the bottom screen onto it (src/port/duo/DualScreen.cpp).
 * Ported from Dualkinian's DualScreenHudPresentation.
 */
public class DualScreenPresentation extends Presentation {
    private static final String TAG = "DualScreenPresentation";

    // Implemented in src/port/duo/DualScreen.cpp.
    private static native void nativeSurfaceChanged(Surface surface, int width, int height);
    private static native void nativeSurfaceDestroyed();

    private final SurfaceHolder.Callback surfaceCallback = new SurfaceHolder.Callback() {
        @Override
        public void surfaceCreated(SurfaceHolder holder) {
            // surfaceChanged() always follows with the actual size.
        }

        @Override
        public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
            try {
                nativeSurfaceChanged(holder.getSurface(), width, height);
            } catch (UnsatisfiedLinkError e) {
                Log.w(TAG, "Game library not loaded; bottom screen unavailable", e);
            }
        }

        @Override
        public void surfaceDestroyed(SurfaceHolder holder) {
            try {
                nativeSurfaceDestroyed();
            } catch (UnsatisfiedLinkError e) {
                Log.w(TAG, "Game library not loaded", e);
            }
        }
    };

    public DualScreenPresentation(Context outerContext, Display display) {
        super(outerContext, display);
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        // Never take input focus from the game's activity: controller key events go to the focused window.
        if (getWindow() != null) {
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                    | WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        }

        SurfaceView surfaceView = new SurfaceView(getContext());
        surfaceView.getHolder().addCallback(surfaceCallback);
        setContentView(surfaceView, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
    }

    @Override
    public void dismiss() {
        try {
            super.dismiss();
        } catch (Exception e) {
            Log.w(TAG, "Error dismissing the bottom-screen presentation", e);
        }
    }
}
