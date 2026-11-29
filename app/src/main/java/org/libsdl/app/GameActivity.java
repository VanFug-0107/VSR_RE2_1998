package org.libsdl.app;

import android.app.Activity;
import android.content.Context;
import android.graphics.*;
import android.graphics.drawable.GradientDrawable;
import android.media.MediaPlayer;
import android.os.Bundle;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.nio.ByteBuffer;
import java.nio.IntBuffer;

public class GameActivity extends Activity {
  static { System.loadLibrary("main"); }
  public static native String NativeInit(String dataPath);
  public static native String NativeGetStatus();
  public static native void NativeAction(int cmd, int arg);
  public static native void NativeRender(int... pixels);

  private MediaPlayer sfxPlayer;
  private void playGunshot() {
    try {
      if (sfxPlayer != null) { sfxPlayer.stop(); sfxPlayer.release(); sfxPlayer = null; }
      File src = new File(gameDataPath, "Common/Sound/ARMS/WEAPON01.SAP");
      if (!src.exists()) src = new File(gameDataPath, "COMMON/SOUND/ARMS/WEAPON01.SAP");
      if (!src.exists()) return;
      File out = new File(getCacheDir(), "shot.wav");
      try (FileInputStream fis = new FileInputStream(src); FileOutputStream fos = new FileOutputStream(out)) {
        fis.skip(8); ByteBuffer hdr = ByteBuffer.allocate(32); int n = fis.read(hdr.array()), skip = 0;
        for (int i = 0; i < n - 3; i++) if (hdr.get(i) == 'R' && hdr.get(i + 1) == 'I' && hdr.get(i + 2) == 'F' && hdr.get(i + 3) == 'F') { skip = i; break; }
        fos.write(hdr.array(), skip, n - skip);
        ByteBuffer buf = ByteBuffer.allocate(4096); int r;
        while ((r = fis.read(buf.array())) != -1) fos.write(buf.array(), 0, r);
      }
      sfxPlayer = new MediaPlayer(); sfxPlayer.setDataSource(out.getAbsolutePath()); sfxPlayer.prepare(); sfxPlayer.start();
    } catch (Exception ignored) {}
  }
  private MediaPlayer bgmPlayer;
  private String gameDataPath;

  private void playOriginalBGM(String trackName) {
    try {
      if (bgmPlayer != null) { bgmPlayer.stop(); bgmPlayer.release(); bgmPlayer = null; }
      File bgmDir = new File(gameDataPath, "Common/Sound/BGM");
      if (!bgmDir.exists()) bgmDir = new File(gameDataPath, "COMMON/SOUND/BGM");
      File src = new File(bgmDir, trackName); if (!src.exists()) return;
      File outWav = new File(getCacheDir(), "current_bgm.wav");
      try (FileInputStream fis = new FileInputStream(src); FileOutputStream fos = new FileOutputStream(outWav)) {
        fis.skip(8); ByteBuffer hdr = ByteBuffer.allocate(32); int n = fis.read(hdr.array()), skip = 0;
        for (int i = 0; i < n - 3; i++) if (hdr.get(i) == 'R' && hdr.get(i + 1) == 'I' && hdr.get(i + 2) == 'F' && hdr.get(i + 3) == 'F') { skip = i; break; }
        fos.write(hdr.array(), skip, n - skip);
        ByteBuffer buf = ByteBuffer.allocate(8192); int r;
        while ((r = fis.read(buf.array())) != -1) fos.write(buf.array(), 0, r);
      }
      bgmPlayer = new MediaPlayer(); bgmPlayer.setDataSource(outWav.getAbsolutePath());
      bgmPlayer.setLooping(true); bgmPlayer.prepare(); bgmPlayer.start();
    } catch (Exception ignored) {}
  }

  private static class RenderView extends View {
    private final IntBuffer buf = IntBuffer.allocate(320 * 240);
    private final Bitmap bmp = Bitmap.createBitmap(320, 240, Bitmap.Config.ARGB_8888);
    private final Paint paint = new Paint();
    private final Rect dst = new Rect();
    public RenderView(Context ctx, String path) { super(ctx); NativeInit(path); paint.setColor(Color.WHITE); paint.setTextSize(24); paint.setAntiAlias(true); paint.setShadowLayer(4, 2, 2, Color.BLACK); }
    @Override protected void onDraw(Canvas c) {
      NativeRender(buf.array()); bmp.setPixels(buf.array(), 0, 320, 0, 0, 320, 240);
      dst.set(0, 0, getWidth(), getHeight()); c.drawBitmap(bmp, null, dst, null);
      c.drawText(NativeGetStatus(), 24, 42, paint); postInvalidateDelayed(16);
    }
  }

  private LinearLayout menuOverlay; private FrameLayout hudOverlay;

  @Override protected void onCreate(Bundle savedInstanceState) {
    super.onCreate(savedInstanceState);
    gameDataPath = getIntent().getStringExtra("data_path");
    if (gameDataPath == null) gameDataPath = "/sdcard/VSR_RE2_1998/data";
    FrameLayout root = new FrameLayout(this); root.addView(new RenderView(this, gameDataPath));
    playOriginalBGM("MAIN00.SAP");

    menuOverlay = new LinearLayout(this); menuOverlay.setOrientation(LinearLayout.VERTICAL);
    menuOverlay.setGravity(Gravity.CENTER_HORIZONTAL | Gravity.BOTTOM); menuOverlay.setPadding(0, 0, 0, 44);
    Button b0 = makeBtn("NEW GAME — LEON S. KENNEDY"); b0.setOnClickListener(v -> startMode(0)); menuOverlay.addView(b0);
    Button b1 = makeBtn("NEW GAME — CLAIRE REDFIELD"); b1.setOnClickListener(v -> startMode(1)); menuOverlay.addView(b1);
    root.addView(menuOverlay);

    hudOverlay = new FrameLayout(this); hudOverlay.setVisibility(View.GONE);
    addDir(hudOverlay, "▲", 110, 180, 1); addDir(hudOverlay, "▼", 110, 30, 2);
    addDir(hudOverlay, "◀", 30, 105, 3); addDir(hudOverlay, "▶", 190, 105, 4);
    addActBtn(hudOverlay, "FIRE", 36, 48, 200, 95, Color.argb(180, 200, 30, 30), 3);
    addActBtn(hudOverlay, "RUN", 255, 48, 160, 95, Color.argb(170, 30, 120, 200), 7);
    addActBtn(hudOverlay, "CAM", 36, 160, 175, 75, Color.argb(160, 60, 60, 75), 5);
    addActBtn(hudOverlay, "ROOM+", 230, 160, 185, 75, Color.argb(160, 45, 130, 70), 6);

    Button tit = new Button(this); tit.setText("TITLE"); tit.setTextColor(Color.WHITE); tit.setBackgroundColor(Color.argb(160, 50, 50, 60));
    FrameLayout.LayoutParams tLp = new FrameLayout.LayoutParams(150, 75, Gravity.TOP | Gravity.END); tLp.setMargins(0, 20, 195, 0); tit.setLayoutParams(tLp);
    tit.setOnClickListener(v -> { NativeAction(4, 0); hudOverlay.setVisibility(View.GONE); menuOverlay.setVisibility(View.VISIBLE); playOriginalBGM("MAIN00.SAP"); });
    hudOverlay.addView(tit); root.addView(hudOverlay);

    Button ex = new Button(this); ex.setText("EXIT"); ex.setTextColor(Color.WHITE); ex.setBackgroundColor(Color.argb(190, 190, 20, 20));
    FrameLayout.LayoutParams eLp = new FrameLayout.LayoutParams(160, 75, Gravity.TOP | Gravity.END); eLp.setMargins(0, 20, 20, 0); ex.setLayoutParams(eLp);
    ex.setOnClickListener(v -> finish()); root.addView(ex);
    setContentView(root);
  }

  @Override protected void onDestroy() { super.onDestroy(); if (bgmPlayer != null) { bgmPlayer.stop(); bgmPlayer.release(); } }
  private Button makeBtn(String t) {
    Button b = new Button(this); b.setText(t); b.setTextColor(Color.WHITE); b.setTypeface(Typeface.DEFAULT_BOLD);
    GradientDrawable gd = new GradientDrawable(); gd.setColor(Color.argb(200, 25, 10, 12)); gd.setStroke(2, Color.parseColor("#E51919")); gd.setCornerRadius(14);
    b.setBackground(gd); LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(540, 86); lp.setMargins(0, 8, 0, 8); b.setLayoutParams(lp); return b;
  }
  private void addDir(FrameLayout p, String s, int l, int bot, int d) {
    Button b = new Button(this); b.setText(s); b.setTextColor(Color.WHITE); b.setBackgroundColor(Color.argb(140, 40, 40, 48));
    FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(80, 80, Gravity.BOTTOM | Gravity.START); lp.setMargins(l, 0, 0, bot); b.setLayoutParams(lp);
    b.setOnTouchListener((v, e) -> { int a = e.getActionMasked(); NativeAction(2, (a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_MOVE) ? d : 0); return true; });
    p.addView(b);
  }
  private void addActBtn(FrameLayout p, String s, int right, int bot, int w, int h, int col, int cmd) {
    Button b = new Button(this); b.setText(s); b.setTextColor(Color.WHITE); b.setTypeface(Typeface.DEFAULT_BOLD); b.setBackgroundColor(col);
    FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(w, h, Gravity.BOTTOM | Gravity.END); lp.setMargins(0, 0, right, bot); b.setLayoutParams(lp);
    b.setOnTouchListener((v, e) -> { int d = e.getActionMasked() == MotionEvent.ACTION_DOWN ? 1 : 0; NativeAction(cmd, d); if (cmd == 3 && d == 1) playGunshot(); return true; });
    p.addView(b);
  }
  private void startMode(int c) { NativeAction(1, c); menuOverlay.setVisibility(View.GONE); hudOverlay.setVisibility(View.VISIBLE); playOriginalBGM("MAIN02.SAP"); }
}
