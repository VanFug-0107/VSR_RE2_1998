package org.libsdl.app;

import android.app.Activity;
import android.content.Context;
import android.graphics.*;
import android.graphics.drawable.GradientDrawable;
import android.media.*;
import android.os.Bundle;
import android.view.*;
import android.widget.*;

public class GameActivity extends Activity {
    static { System.loadLibrary("retro"); System.loadLibrary("main"); }

    public static native boolean NativeStartVSR(String romPath, String dirPath);
    public static native void NativeStopVSR();
    public static native int NativePullVideo(int[] outPixels);
    public static native int NativePullAudio(short[] outPcm, int maxSamples);
    public static native void NativeSetButton(int btnId, boolean pressed);
    public static native boolean NativeSnapshot(boolean load);

    private volatile boolean audioRunning = false;
    private AudioTrack audioTrack;

    private static class VsrRenderView extends View {
        private final int[] pixels = new int[640 * 480];
        private Bitmap bmp = Bitmap.createBitmap(320, 240, Bitmap.Config.ARGB_8888);
        private final Rect src = new Rect(), dst = new Rect();
        private final Paint paint = new Paint();

        public VsrRenderView(Context ctx) { super(ctx); paint.setFilterBitmap(true); }

        @Override
        protected void onDraw(Canvas canvas) {
            canvas.drawColor(Color.BLACK);
            int dim = NativePullVideo(pixels);
            int w = (dim >> 16) & 0xFFFF, h = dim & 0xFFFF;
            if (w > 0 && h > 0) {
                if (bmp.getWidth() != w || bmp.getHeight() != h) bmp = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
                bmp.setPixels(pixels, 0, w, 0, 0, w, h);
                src.set(0, 0, w, h);
                int vw = getWidth(), vh = getHeight();
                int targetW = Math.min(vw, (vh * 4) / 3);
                int left = (vw - targetW) / 2;
                dst.set(left, 0, left + targetW, vh);
                canvas.drawBitmap(bmp, src, dst, paint);
            }
            postInvalidateDelayed(16);
        }
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().getDecorView().setSystemUiVisibility(5894);

        String romPath = getIntent().getStringExtra("rom_path");
        String dataPath = getIntent().getStringExtra("data_path");
        if (romPath == null || !NativeStartVSR(romPath, dataPath)) {
            Toast.makeText(this, "VSR ERROR: Failed to load RE2 executable", Toast.LENGTH_LONG).show();
            finish(); return;
        }

        startAudioThread();
        FrameLayout root = new FrameLayout(this);
        root.addView(new VsrRenderView(this));

        FrameLayout hud = new FrameLayout(this);
        addPadBtn(hud, "▲", 115, 210, 95, 95, Gravity.BOTTOM | Gravity.START, 4);
        addPadBtn(hud, "▼", 115, 25,  95, 95, Gravity.BOTTOM | Gravity.START, 5);
        addPadBtn(hud, "◀", 20,  118, 95, 95, Gravity.BOTTOM | Gravity.START, 6);
        addPadBtn(hud, "▶", 210, 118, 95, 95, Gravity.BOTTOM | Gravity.START, 7);

        addPadBtn(hud, "L1",       25, 340, 130, 75, Gravity.BOTTOM | Gravity.START, 10);
        addPadBtn(hud, "R1 (AIM)", 25, 340, 160, 75, Gravity.BOTTOM | Gravity.END, 11);

        addPadBtn(hud, "✕ ACT", 125, 25,  105, 95, Gravity.BOTTOM | Gravity.END, 0);
        addPadBtn(hud, "□ RUN", 235, 118, 105, 95, Gravity.BOTTOM | Gravity.END, 1);
        addPadBtn(hud, "○",     20,  118, 95,  95, Gravity.BOTTOM | Gravity.END, 8);
        addPadBtn(hud, "△ MAP", 125, 210, 105, 95, Gravity.BOTTOM | Gravity.END, 9);

        addPadBtn(hud, "INV / START", 220, 20, 180, 65, Gravity.TOP | Gravity.START, 3);
        addPadBtn(hud, "SELECT",      415, 20, 130, 65, Gravity.TOP | Gravity.START, 2);

        addUtilBtn(hud, "SAVE", 340, v -> Toast.makeText(this, NativeSnapshot(false) ? "Snapshot Saved" : "Failed", Toast.LENGTH_SHORT).show());
        addUtilBtn(hud, "LOAD", 180, v -> Toast.makeText(this, NativeSnapshot(true) ? "Snapshot Loaded" : "No Snapshot", Toast.LENGTH_SHORT).show());
        addUtilBtn(hud, "EXIT", 20,  v -> finish());

        root.addView(hud);
        setContentView(root);
    }

    private void addPadBtn(FrameLayout p, String label, int xM, int yM, int w, int h, int grav, int btnId) {
        Button b = new Button(this);
        b.setText(label); b.setTextColor(Color.WHITE); b.setTextSize(12);
        b.setTypeface(Typeface.DEFAULT_BOLD); b.setPadding(0, 0, 0, 0);
        GradientDrawable gd = new GradientDrawable();
        gd.setColor(Color.argb(115, 30, 30, 38));
        gd.setStroke(2, Color.argb(150, 220, 40, 40)); gd.setCornerRadius(20);
        b.setBackground(gd);

        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(w, h, grav);
        lp.setMargins((grav & Gravity.START) == Gravity.START ? xM : 0,
                      (grav & Gravity.TOP) == Gravity.TOP ? yM : 0,
                      (grav & Gravity.END) == Gravity.END ? xM : 0,
                      (grav & Gravity.BOTTOM) == Gravity.BOTTOM ? yM : 0);
        b.setLayoutParams(lp);
        b.setOnTouchListener((v, e) -> {
            int act = e.getActionMasked();
            if (act == MotionEvent.ACTION_DOWN || act == MotionEvent.ACTION_POINTER_DOWN) {
                NativeSetButton(btnId, true); gd.setColor(Color.argb(190, 200, 30, 30));
            } else if (act == MotionEvent.ACTION_UP || act == MotionEvent.ACTION_POINTER_UP || act == MotionEvent.ACTION_CANCEL) {
                NativeSetButton(btnId, false); gd.setColor(Color.argb(115, 30, 30, 38));
            }
            return true;
        });
        p.addView(b);
    }

    private void addUtilBtn(FrameLayout p, String label, int rightM, View.OnClickListener l) {
        Button b = new Button(this);
        b.setText(label); b.setTextColor(Color.WHITE); b.setTextSize(11);
        b.setTypeface(Typeface.DEFAULT_BOLD); b.setBackgroundColor(Color.argb(140, 140, 25, 25));
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(145, 65, Gravity.TOP | Gravity.END);
        lp.setMargins(0, 20, rightM, 0); b.setLayoutParams(lp);
        b.setOnClickListener(l); p.addView(b);
    }

    private void startAudioThread() {
        audioRunning = true;
        new Thread(() -> {
            int minBuf = AudioTrack.getMinBufferSize(44100, AudioFormat.CHANNEL_OUT_STEREO, AudioFormat.ENCODING_PCM_16BIT);
            audioTrack = new AudioTrack(AudioManager.STREAM_MUSIC, 44100, AudioFormat.CHANNEL_OUT_STEREO,
                    AudioFormat.ENCODING_PCM_16BIT, Math.max(minBuf, 4096), AudioTrack.MODE_STREAM);
            audioTrack.play();
            short[] buf = new short[2048];
            while (audioRunning) {
                int n = NativePullAudio(buf, buf.length);
                if (n > 0) audioTrack.write(buf, 0, n);
                else try { Thread.sleep(5); } catch (Exception ignored) {}
            }
            try { audioTrack.stop(); audioTrack.release(); } catch (Exception ignored) {}
        }).start();
    }

    @Override
    protected void onDestroy() { super.onDestroy(); audioRunning = false; NativeStopVSR(); }
}
