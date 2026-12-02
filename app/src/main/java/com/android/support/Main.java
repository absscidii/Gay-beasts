package com.android.support;

import android.app.Activity;
import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;

/**
 * Entry point. The game's launcher activity calls Main.Start(this) from onCreate.
 */
public class Main {
    private static final String TAG = "GBMenu";
    private static boolean libLoaded = false;
    private static Menu current;

    static {
        try {
            System.loadLibrary("GBMenu");   // runs JNI_OnLoad -> starts the native worker
            libLoaded = true;
        } catch (Throwable t) {
            Log.e(TAG, "could not load libGBMenu.so", t);
        }
    }

    public static void Start(final Context context) {
        if (!libLoaded || !(context instanceof Activity)) return;
        final Activity activity = (Activity) context;
        // Unity calls setContentView() later in its own onCreate, which would wipe
        // anything we add now, so wait until the UI is up.
        new Handler(Looper.getMainLooper()).postDelayed(new Runnable() {
            @Override public void run() {
                try {
                    if (current != null && current.isFor(activity)) return;
                    current = new Menu(activity);
                    current.show();
                } catch (Throwable t) {
                    Log.e(TAG, "menu failed to start", t);
                }
            }
        }, 2500);
    }
}
