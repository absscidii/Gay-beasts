package com.android.support;

import android.app.Activity;
import android.content.Context;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.util.DisplayMetrics;
import android.util.Log;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.CompoundButton;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Switch;
import android.widget.TextView;

/**
 * Floating mod menu drawn on top of the game's own window (no overlay permission needed,
 * because it lives inside the game activity). Draggable "GB" button opens a panel that is
 * built from the native feature list:
 *   Category_Title | Toggle_Name | SeekBar_Name_min_max | Button_Name
 */
public class Menu {
    private static native String[] GetFeatureList();
    private static native void Changes(Context ctx, int featNum, String featName,
                                       int value, boolean b, String str);

    private static final int ACCENT = Color.parseColor("#FF8A00");
    private static final int PANEL_BG = Color.parseColor("#EE12161C");
    private static final int TEXT = Color.parseColor("#F2F2F2");
    private static final int TEXT_DIM = Color.parseColor("#9AA3AF");

    private final Activity act;
    private final float dp;
    private ViewGroup content;
    private TextView icon;
    private LinearLayout panel;
    private LinearLayout list;
    private boolean open;
    private int iconX, iconY, iconSize;

    public Menu(Activity a) {
        act = a;
        dp = a.getResources().getDisplayMetrics().density;
        iconSize = px(46);
        iconX = px(8);
        iconY = px(80);
    }

    boolean isFor(Activity a) { return a == act; }

    private int px(float v) { return (int) (v * dp + 0.5f); }

    private int screenW() {
        if (content != null && content.getWidth() > 0) return content.getWidth();
        DisplayMetrics m = act.getResources().getDisplayMetrics();
        return m.widthPixels;
    }

    private int screenH() {
        if (content != null && content.getHeight() > 0) return content.getHeight();
        DisplayMetrics m = act.getResources().getDisplayMetrics();
        return m.heightPixels;
    }

    private static int clamp(int v, int lo, int hi) { return Math.max(lo, Math.min(hi, v)); }

    // ---------------------------------------------------------------- setup

    public void show() {
        content = (ViewGroup) act.findViewById(android.R.id.content);
        if (content == null) return;

        panel = new LinearLayout(act);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setPadding(px(10), px(8), px(10), px(10));
        panel.setBackground(rounded(PANEL_BG, 14, ACCENT, 1));
        panel.setVisibility(View.GONE);

        // header
        LinearLayout header = new LinearLayout(act);
        header.setOrientation(LinearLayout.HORIZONTAL);
        header.setGravity(Gravity.CENTER_VERTICAL);
        TextView title = new TextView(act);
        title.setText("GANG BEASTS MENU");
        title.setTextColor(ACCENT);
        title.setTextSize(14);
        title.setPadding(px(2), px(2), px(2), px(6));
        header.addView(title, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
        TextView close = new TextView(act);
        close.setText("✕");
        close.setTextColor(TEXT);
        close.setTextSize(16);
        close.setPadding(px(10), px(2), px(4), px(6));
        close.setOnClickListener(new View.OnClickListener() {
            @Override public void onClick(View v) { setOpen(false); }
        });
        header.addView(close, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        panel.addView(header);

        ScrollView scroll = new ScrollView(act);
        list = new LinearLayout(act);
        list.setOrientation(LinearLayout.VERTICAL);
        scroll.addView(list, new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        panel.addView(scroll, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));
        buildList();

        FrameLayout.LayoutParams pp = new FrameLayout.LayoutParams(panelW(), panelH(),
                Gravity.TOP | Gravity.LEFT);
        content.addView(panel, pp);

        // floating icon (added last so it sits above the panel)
        icon = new TextView(act);
        icon.setText("GB");
        icon.setGravity(Gravity.CENTER);
        icon.setTextColor(Color.WHITE);
        icon.setTextSize(15);
        icon.setBackground(rounded(ACCENT, 23, Color.WHITE, 2));
        icon.setAlpha(0.9f);
        icon.setOnTouchListener(new DragListener());
        FrameLayout.LayoutParams ip = new FrameLayout.LayoutParams(iconSize, iconSize,
                Gravity.TOP | Gravity.LEFT);
        ip.leftMargin = iconX;
        ip.topMargin = iconY;
        content.addView(icon, ip);
    }

    private int panelW() { return Math.min(px(330), (int) (screenW() * 0.62f)); }
    private int panelH() { return (int) (screenH() * 0.80f); }

    private GradientDrawable rounded(int fill, int radiusDp, int stroke, int strokeDp) {
        GradientDrawable g = new GradientDrawable();
        g.setColor(fill);
        g.setCornerRadius(px(radiusDp));
        g.setStroke(px(strokeDp), stroke);
        return g;
    }

    // ------------------------------------------------------------- features

    private void buildList() {
        list.removeAllViews();
        String[] feats;
        try {
            feats = GetFeatureList();
        } catch (Throwable t) {
            Log.e("GBMenu", "GetFeatureList failed", t);
            feats = new String[0];
        }
        for (int i = 0; i < feats.length; i++) addFeature(i, feats[i]);
    }

    private void addFeature(final int idx, String f) {
        int us = f.indexOf('_');
        if (us < 0) return;
        String type = f.substring(0, us);
        String rest = f.substring(us + 1);

        if (type.equals("Category")) {
            TextView t = new TextView(act);
            t.setText(rest);
            t.setTextColor(TEXT_DIM);
            t.setTextSize(12);
            t.setPadding(px(2), px(4), px(2), px(8));
            list.addView(t);

        } else if (type.equals("Toggle")) {
            final String name = rest;
            Switch sw = new Switch(act);
            sw.setText(name);
            sw.setTextColor(TEXT);
            sw.setTextSize(14);
            sw.setPadding(px(2), px(6), px(2), px(6));
            sw.setOnCheckedChangeListener(new CompoundButton.OnCheckedChangeListener() {
                @Override public void onCheckedChanged(CompoundButton b, boolean checked) {
                    send(idx, name, 0, checked);
                }
            });
            list.addView(sw, new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        } else if (type.equals("SeekBar")) {
            int l2 = rest.lastIndexOf('_');
            int l1 = l2 > 0 ? rest.lastIndexOf('_', l2 - 1) : -1;
            if (l1 < 0) return;
            final String name = rest.substring(0, l1);
            final int min, max;
            try {
                min = Integer.parseInt(rest.substring(l1 + 1, l2));
                max = Integer.parseInt(rest.substring(l2 + 1));
            } catch (NumberFormatException e) {
                return;
            }
            final int def = clamp(100, min, max);   // every slider is a percentage; 100 = stock

            final TextView label = new TextView(act);
            label.setTextColor(TEXT);
            label.setTextSize(13);
            label.setText(name + ": " + def);
            label.setPadding(px(2), px(8), px(2), 0);
            list.addView(label);

            SeekBar sb = new SeekBar(act);
            sb.setMax(max - min);
            sb.setProgress(def - min);
            sb.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
                @Override public void onProgressChanged(SeekBar s, int p, boolean fromUser) {
                    int v = p + min;
                    label.setText(name + ": " + v);
                    if (fromUser) send(idx, name, v, false);
                }
                @Override public void onStartTrackingTouch(SeekBar s) {}
                @Override public void onStopTrackingTouch(SeekBar s) {}
            });
            list.addView(sb, new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        } else if (type.equals("Button")) {
            final String name = rest;
            Button b = new Button(act);
            b.setText(name);
            b.setTextColor(Color.WHITE);
            b.setAllCaps(false);
            b.setBackground(rounded(Color.parseColor("#3A4350"), 8, ACCENT, 1));
            b.setOnClickListener(new View.OnClickListener() {
                @Override public void onClick(View v) {
                    send(idx, name, 0, false);
                    if (name.contains("Reset")) buildList();   // put every widget back to stock
                }
            });
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            lp.topMargin = px(12);
            list.addView(b, lp);
        }
    }

    private void send(int idx, String name, int value, boolean b) {
        try {
            Changes(act, idx, name, value, b, "");
        } catch (Throwable t) {
            Log.e("GBMenu", "Changes failed", t);
        }
    }

    // ----------------------------------------------------------- open/drag

    private void setOpen(boolean o) {
        open = o;
        if (o) {
            panel.getLayoutParams().width = panelW();
            panel.getLayoutParams().height = panelH();
            positionPanel();
            panel.setVisibility(View.VISIBLE);
        } else {
            panel.setVisibility(View.GONE);
        }
    }

    private void positionPanel() {
        FrameLayout.LayoutParams p = (FrameLayout.LayoutParams) panel.getLayoutParams();
        int gap = px(8);
        int left = iconX + iconSize + gap;
        if (left + p.width > screenW()) left = iconX - gap - p.width;
        p.leftMargin = clamp(left, 0, Math.max(0, screenW() - p.width));
        p.topMargin = clamp(iconY, 0, Math.max(0, screenH() - p.height));
        panel.setLayoutParams(p);
    }

    private void positionIcon() {
        FrameLayout.LayoutParams p = (FrameLayout.LayoutParams) icon.getLayoutParams();
        p.leftMargin = iconX;
        p.topMargin = iconY;
        icon.setLayoutParams(p);
    }

    private class DragListener implements View.OnTouchListener {
        private float downX, downY;
        private int startX, startY;
        private boolean moved;

        @Override public boolean onTouch(View v, MotionEvent e) {
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    downX = e.getRawX();
                    downY = e.getRawY();
                    startX = iconX;
                    startY = iconY;
                    moved = false;
                    return true;
                case MotionEvent.ACTION_MOVE: {
                    float dx = e.getRawX() - downX, dy = e.getRawY() - downY;
                    if (!moved && Math.hypot(dx, dy) > px(8)) moved = true;
                    if (moved) {
                        iconX = clamp(startX + (int) dx, 0, Math.max(0, screenW() - iconSize));
                        iconY = clamp(startY + (int) dy, 0, Math.max(0, screenH() - iconSize));
                        positionIcon();
                        if (open) positionPanel();
                    }
                    return true;
                }
                case MotionEvent.ACTION_UP:
                    if (!moved) setOpen(!open);
                    return true;
                default:
                    return false;
            }
        }
    }
}
