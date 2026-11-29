package org.libsdl.app;

import android.app.Activity;
import android.content.Context;
import android.graphics.*;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.view.*;
import android.widget.*;
import java.nio.IntBuffer;

public class GameActivity extends Activity {
    static { System.loadLibrary("main"); }
    public static native String NativeInit(String dataPath);
    public static native void NativeAction(int cmd, int arg);
    public static native void NativeRender(int... pixels);

    private static class RenderView extends View {
        private final IntBuffer buf = IntBuffer.allocate(320 * 240);
        private final Bitmap bmp = Bitmap.createBitmap(320, 240, Bitmap.Config.ARGB_8888);
        private final Paint paint = new Paint();
        private final Rect dst = new Rect();
        private final String status;
        public RenderView(Context ctx, String path) {
            super(ctx); status = NativeInit(path);
            paint.setColor(Color.WHITE); paint.setTextSize(26); paint.setAntiAlias(true);
        }
        @Override protected void onDraw(Canvas c) {
            NativeRender(buf.array()); bmp.setPixels(buf.array(), 0, 320, 0, 0, 320, 240);
            dst.set(0, 0, getWidth(), getHeight()); c.drawBitmap(bmp, null, dst, null);
            c.drawText(status, 24, 44, paint); postInvalidateDelayed(16);
        }
    }

    private LinearLayout menuOverlay; private FrameLayout hudOverlay;

    @Override protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        String dataPath = getIntent().getStringExtra("data_path");
        if (dataPath == null) dataPath = "/sdcard/VSR_RE2_1998/data";
        FrameLayout root = new FrameLayout(this); root.addView(new RenderView(this, dataPath));

        menuOverlay = new LinearLayout(this); menuOverlay.setOrientation(LinearLayout.VERTICAL);
        menuOverlay.setGravity(Gravity.CENTER_HORIZONTAL | Gravity.BOTTOM); menuOverlay.setPadding(0, 0, 0, 48);
        Button b0 = makeBtn("NEW GAME — LEON S. KENNEDY"); b0.setOnClickListener(v -> startMode(0)); menuOverlay.addView(b0);
        Button b1 = makeBtn("NEW GAME — CLAIRE REDFIELD"); b1.setOnClickListener(v -> startMode(1)); menuOverlay.addView(b1);
        root.addView(menuOverlay);

        hudOverlay = new FrameLayout(this); hudOverlay.setVisibility(View.GONE);
        addDir(hudOverlay, "▲", 110, 180, 1); addDir(hudOverlay, "▼", 110, 30, 2);
        addDir(hudOverlay, "◀", 30, 105, 3);  addDir(hudOverlay, "▶", 190, 105, 4);

        Button act = new Button(this); act.setText("ACTION / FIRE"); act.setTextColor(Color.WHITE); act.setBackgroundColor(Color.argb(170, 200, 30, 30));
        FrameLayout.LayoutParams aLp = new FrameLayout.LayoutParams(220, 100, Gravity.BOTTOM | Gravity.END); aLp.setMargins(0, 0, 36, 48); act.setLayoutParams(aLp);
        act.setOnTouchListener((v, e) -> { NativeAction(3, e.getActionMasked() == MotionEvent.ACTION_DOWN ? 1 : 0); return true; });
        hudOverlay.addView(act);

        Button tit = new Button(this); tit.setText("TITLE"); tit.setTextColor(Color.WHITE); tit.setBackgroundColor(Color.argb(160, 50, 50, 60));
        FrameLayout.LayoutParams tLp = new FrameLayout.LayoutParams(150, 75, Gravity.TOP | Gravity.END); tLp.setMargins(0, 20, 195, 0); tit.setLayoutParams(tLp);
        tit.setOnClickListener(v -> { NativeAction(4, 0); hudOverlay.setVisibility(View.GONE); menuOverlay.setVisibility(View.VISIBLE); });
        hudOverlay.addView(tit);
        root.addView(hudOverlay);

        Button ex = new Button(this); ex.setText("EXIT"); ex.setTextColor(Color.WHITE); ex.setBackgroundColor(Color.argb(190, 190, 20, 20));
        FrameLayout.LayoutParams eLp = new FrameLayout.LayoutParams(160, 75, Gravity.TOP | Gravity.END); eLp.setMargins(0, 20, 20, 0); ex.setLayoutParams(eLp);
        ex.setOnClickListener(v -> finish()); root.addView(ex);
        setContentView(root);
    }

    private Button makeBtn(String t) {
        Button b = new Button(this); b.setText(t); b.setTextColor(Color.WHITE); b.setTypeface(Typeface.DEFAULT_BOLD);
        GradientDrawable gd = new GradientDrawable(); gd.setColor(Color.argb(200, 25, 10, 12)); gd.setStroke(2, Color.parseColor("#E51919")); gd.setCornerRadius(14);
        b.setBackground(gd); LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(540, 88); lp.setMargins(0, 8, 0, 8); b.setLayoutParams(lp); return b;
    }

    private void addDir(FrameLayout p, String s, int l, int bot, int d) {
        Button b = new Button(this); b.setText(s); b.setTextColor(Color.WHITE); b.setBackgroundColor(Color.argb(140, 40, 40, 48));
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(80, 80, Gravity.BOTTOM | Gravity.START); lp.setMargins(l, 0, 0, bot); b.setLayoutParams(lp);
        b.setOnTouchListener((v, e) -> { int a = e.getActionMasked(); NativeAction(2, (a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_MOVE) ? d : 0); return true; });
        p.addView(b);
    }

    private void startMode(int c) { NativeAction(1, c); menuOverlay.setVisibility(View.GONE); hudOverlay.setVisibility(View.VISIBLE); }
}
