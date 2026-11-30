package org.libsdl.app;

import android.app.Activity;
import android.content.Context;
import android.graphics.*;
import android.graphics.drawable.GradientDrawable;
import android.media.*;
import android.os.Bundle;
import android.view.*;
import android.widget.*;
import java.io.File;
import java.nio.IntBuffer;
import java.nio.ShortBuffer;

public class GameActivity extends Activity {
  static { System.loadLibrary("main"); }
  public static native String NativeInit(String dataPath);
  public static native String NativeGetStatus();
  public static native int NativeAction(int cmd, int arg);
  public static native void NativeRender(int... pixels);
  public static native int NativeDecodeSap(String sapPath, IntBuffer meta, ShortBuffer outPcm);

  private AudioTrack bgmTrack;
  private volatile boolean bgmPlaying = false;
  private String gameDataPath;
  private int scenIdx = 0, diffIdx = 1;

  private File findSap(String subDir, String fileName) {
    File d = new File(gameDataPath, subDir); if (!d.exists()) d = new File(gameDataPath, subDir.toUpperCase()); if (!d.exists()) return null;
    File f = new File(d, fileName); if (!f.exists()) f = new File(d, fileName.toLowerCase()); return f.exists() ? f : null;
  }

  private void playOriginalBGM(String trackName) {
    stopBGM(); File src = findSap("Common/Sound/BGM", trackName); if (src == null) return; bgmPlaying = true;
    new Thread(() -> {
      try {
        IntBuffer meta = IntBuffer.allocate(4); ShortBuffer sb = ShortBuffer.allocate(2400000);
        int samples = NativeDecodeSap(src.getAbsolutePath(), meta, sb); if (samples <= 0 || !bgmPlaying) return;
        int rate = meta.get(0) > 0 ? meta.get(0) : 22050, chCfg = (meta.get(1) == 1) ? AudioFormat.CHANNEL_OUT_MONO : AudioFormat.CHANNEL_OUT_STEREO;
        int minBuf = AudioTrack.getMinBufferSize(rate, chCfg, AudioFormat.ENCODING_PCM_16BIT);
        AudioTrack at = new AudioTrack(AudioManager.STREAM_MUSIC, rate, chCfg, AudioFormat.ENCODING_PCM_16BIT, Math.max(minBuf, 8192), AudioTrack.MODE_STREAM);
        bgmTrack = at; at.play(); int offset = 0, step = 4096;
        while (bgmPlaying) { int len = Math.min(step, samples - offset); at.write(sb.array(), offset, len); offset += len; if (offset >= samples) offset = 0; }
      } catch (Exception ignored) {}
    }).start();
  }

  private void stopBGM() { bgmPlaying = false; if (bgmTrack != null) { try { bgmTrack.stop(); bgmTrack.release(); } catch (Exception ignored) {} bgmTrack = null; } }

  private void playSFX(String subDir, String fileName) {
    File src = findSap(subDir, fileName); if (src == null) return;
    new Thread(() -> {
      try {
        IntBuffer meta = IntBuffer.allocate(4); ShortBuffer sb = ShortBuffer.allocate(262144);
        int samples = NativeDecodeSap(src.getAbsolutePath(), meta, sb); if (samples <= 0) return;
        int rate = meta.get(0) > 0 ? meta.get(0) : 22050, ch = meta.get(1) > 0 ? meta.get(1) : 1;
        AudioTrack at = new AudioTrack(AudioManager.STREAM_MUSIC, rate, ch == 1 ? AudioFormat.CHANNEL_OUT_MONO : AudioFormat.CHANNEL_OUT_STEREO, AudioFormat.ENCODING_PCM_16BIT, samples * 2, AudioTrack.MODE_STATIC);
        at.write(sb.array(), 0, samples); at.play(); Thread.sleep((samples * 1000L) / Math.max(1, rate * ch) + 120); at.stop(); at.release();
      } catch (Exception ignored) {}
    }).start();
  }
  private static class RenderView extends View {
    private final IntBuffer buf = IntBuffer.allocate(320 * 240);
    private final Bitmap bmp = Bitmap.createBitmap(320, 240, Bitmap.Config.ARGB_8888);
    private final Paint paint = new Paint();
    private final Rect dst = new Rect();
    public Button actRef;
    public RenderView(Context ctx, String path) { super(ctx); NativeInit(path); paint.setColor(Color.WHITE); paint.setTextSize(22); paint.setAntiAlias(true); paint.setShadowLayer(4, 2, 2, Color.BLACK); }
    @Override protected void onDraw(Canvas c) {
      NativeRender(buf.array()); bmp.setPixels(buf.array(), 0, 320, 0, 0, 320, 240);
      dst.set(0, 0, getWidth(), getHeight()); c.drawBitmap(bmp, null, dst, null);
      String st = NativeGetStatus(); c.drawText(st, 20, 38, paint); if (actRef != null) { boolean showAct = st.contains("TAP ACT") || st.contains("INVENTORY"); actRef.setVisibility(showAct ? View.VISIBLE : View.GONE); } int sfx = NativeAction(14, 0);
      if (sfx == 6) playSFX("Common/Sound/CORE", "CORE11.SAP");
      else if (sfx == 7) playSFX("Common/Sound/CORE", "CORE15.SAP");
      int sfx = NativeAction(14, 0);
      if (sfx == 6) playSFX("Common/Sound/CORE", "CORE11.SAP");
      else if (sfx == 7) playSFX("Common/Sound/CORE", "CORE15.SAP");
      postInvalidateDelayed(16);
    }
  }

  private LinearLayout menuOverlay; private FrameLayout hudOverlay;

  @Override protected void onCreate(Bundle savedInstanceState) {
    super.onCreate(savedInstanceState);
    gameDataPath = getIntent().getStringExtra("data_path"); if (gameDataPath == null) gameDataPath = "/sdcard/VSR_RE2_1998/data";
    FrameLayout root = new FrameLayout(this); RenderView rv = new RenderView(this, gameDataPath); root.addView(rv); playOriginalBGM("MAIN00.SAP");

    menuOverlay = new LinearLayout(this); menuOverlay.setOrientation(LinearLayout.VERTICAL);
    menuOverlay.setGravity(Gravity.CENTER_HORIZONTAL | Gravity.BOTTOM); menuOverlay.setPadding(0, 0, 0, 18);

    Button bLoad = makeClassicMenuBtn("LOAD GAME");
    bLoad.setOnClickListener(v -> {
      playSFX("Common/Sound/CORE", "CORE01.SAP");
      if (NativeAction(13, 0) == 5) { menuOverlay.setVisibility(View.GONE); hudOverlay.setVisibility(View.VISIBLE); playOriginalBGM("MAIN02.SAP"); }
      else Toast.makeText(this, "NO SAVED DATA IN SLOT 1", Toast.LENGTH_SHORT).show();
    });

    Button bNewLeon = makeClassicMenuBtn("NEW GAME  (LEON)");
    bNewLeon.setOnClickListener(v -> startMode(0));

    Button bNewClaire = makeClassicMenuBtn("NEW GAME  (CLAIRE)");
    bNewClaire.setOnClickListener(v -> startMode(1));

    LinearLayout optRow = new LinearLayout(this); optRow.setGravity(Gravity.CENTER);
    Button bOptScen = makeClassicOptBtn("OPTION: SCENARIO A");
    bOptScen.setOnClickListener(v -> { scenIdx = (scenIdx + 1) % 2; NativeAction(10, 0); bOptScen.setText(scenIdx == 0 ? "OPTION: SCENARIO A" : "OPTION: SCENARIO B"); playSFX("Common/Sound/CORE", "CORE00.SAP"); });
    Button bOptDiff = makeClassicOptBtn("DIFFICULTY: NORMAL");
    bOptDiff.setOnClickListener(v -> { diffIdx = (diffIdx + 1) % 3; NativeAction(11, 0); bOptDiff.setText(diffIdx == 0 ? "DIFFICULTY: EASY" : (diffIdx == 1 ? "DIFFICULTY: NORMAL" : "DIFFICULTY: HARD")); playSFX("Common/Sound/CORE", "CORE00.SAP"); });
    optRow.addView(bOptScen); optRow.addView(bOptDiff);

    menuOverlay.addView(bLoad); menuOverlay.addView(bNewLeon); menuOverlay.addView(bNewClaire); menuOverlay.addView(optRow);
    root.addView(menuOverlay);

    hudOverlay = new FrameLayout(this); hudOverlay.setVisibility(View.GONE);
    addDir(hudOverlay, "▲", 110, 180, 1); addDir(hudOverlay, "▼", 110, 30, 2); addDir(hudOverlay, "◀", 30, 105, 3); addDir(hudOverlay, "▶", 190, 105, 4);
    addActBtn(hudOverlay, "FIRE", 30, 44, 195, 92, Color.argb(190, 200, 30, 30), 3);
    addActBtn(hudOverlay, "RUN", 240, 44, 150, 92, Color.argb(175, 30, 120, 200), 7);
    Button actBtn = addActBtn(hudOverlay, "ACT / DOOR", 30, 152, 185, 74, Color.argb(195, 45, 145, 75), 6); actBtn.setVisibility(View.GONE); rv.actRef = actBtn;
    
    addActBtn(hudOverlay, "INV", 230, 152, 135, 74, Color.argb(185, 140, 95, 25), 8);
    addActBtn(hudOverlay, "SAVE / NEXT", 380, 152, 165, 74, Color.argb(185, 85, 55, 140), 9);

    Button tit = new Button(this); tit.setText("TITLE"); tit.setTextColor(Color.WHITE); tit.setBackgroundColor(Color.argb(160, 50, 50, 60));
    FrameLayout.LayoutParams tLp = new FrameLayout.LayoutParams(145, 72, Gravity.TOP | Gravity.END); tLp.setMargins(0, 18, 185, 0); tit.setLayoutParams(tLp);
    tit.setOnClickListener(v -> { NativeAction(4, 0); hudOverlay.setVisibility(View.GONE); menuOverlay.setVisibility(View.VISIBLE); playOriginalBGM("MAIN00.SAP"); });
    hudOverlay.addView(tit); root.addView(hudOverlay);

    Button ex = new Button(this); ex.setText("EXIT"); ex.setTextColor(Color.WHITE); ex.setBackgroundColor(Color.argb(190, 190, 20, 20));
    FrameLayout.LayoutParams eLp = new FrameLayout.LayoutParams(150, 72, Gravity.TOP | Gravity.END); eLp.setMargins(0, 18, 18, 0); ex.setLayoutParams(eLp);
    ex.setOnClickListener(v -> finish()); root.addView(ex);
    setContentView(root);
  }

  @Override protected void onDestroy() { super.onDestroy(); stopBGM(); }
  private Button makeClassicMenuBtn(String t) {
    Button b = new Button(this); b.setText(t); b.setTextColor(Color.WHITE); b.setTextSize(17); b.setTypeface(Typeface.SERIF, Typeface.BOLD);
    b.setShadowLayer(6, 2, 2, Color.BLACK); b.setBackgroundColor(Color.TRANSPARENT);
    LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(480, 62); lp.setMargins(0, 0, 0, 0); b.setLayoutParams(lp); return b;
  }
  private Button makeClassicOptBtn(String t) {
    Button b = new Button(this); b.setText(t); b.setTextColor(Color.LTGRAY); b.setTextSize(12); b.setTypeface(Typeface.SERIF);
    b.setShadowLayer(4, 1, 1, Color.BLACK); b.setBackgroundColor(Color.TRANSPARENT);
    LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(260, 54); lp.setMargins(6, 0, 6, 0); b.setLayoutParams(lp); return b;
  }
  private Button makeClassicMenuBtn(String t) {
    Button b = new Button(this); b.setText(t); b.setTextColor(Color.WHITE); b.setTextSize(17); b.setTypeface(Typeface.SERIF, Typeface.BOLD);
    b.setShadowLayer(6, 2, 2, Color.BLACK); b.setBackgroundColor(Color.TRANSPARENT);
    LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(480, 62); lp.setMargins(0, 0, 0, 0); b.setLayoutParams(lp); return b;
  }
  private Button makeClassicOptBtn(String t) {
    Button b = new Button(this); b.setText(t); b.setTextColor(Color.LTGRAY); b.setTextSize(12); b.setTypeface(Typeface.SERIF);
    b.setShadowLayer(4, 1, 1, Color.BLACK); b.setBackgroundColor(Color.TRANSPARENT);
    LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(260, 54); lp.setMargins(6, 0, 6, 0); b.setLayoutParams(lp); return b;
  }
  private Button makeSmallBtn(String t) { Button b = new Button(this); b.setText(t); b.setTextColor(Color.WHITE); b.setTextSize(12); b.setBackgroundColor(Color.argb(190, 40, 20, 25)); LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(210, 68); lp.setMargins(6, 4, 6, 4); b.setLayoutParams(lp); return b; }
  private Button makeBtn(String t) {
    Button b = new Button(this); b.setText(t); b.setTextColor(Color.WHITE); b.setTypeface(Typeface.DEFAULT_BOLD);
    GradientDrawable gd = new GradientDrawable(); gd.setColor(Color.argb(210, 25, 10, 12)); gd.setStroke(2, Color.parseColor("#E51919")); gd.setCornerRadius(14);
    b.setBackground(gd); LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(620, 82); lp.setMargins(0, 6, 0, 6); b.setLayoutParams(lp); return b;
  }
  private void addDir(FrameLayout p, String s, int l, int bot, int d) {
    Button b = new Button(this); b.setText(s); b.setTextColor(Color.WHITE); b.setBackgroundColor(Color.argb(145, 40, 40, 48));
    FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(80, 80, Gravity.BOTTOM | Gravity.START); lp.setMargins(l, 0, 0, bot); b.setLayoutParams(lp);
    b.setOnTouchListener((v, e) -> { int a = e.getActionMasked(); NativeAction(2, (a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_MOVE) ? d : 0); return true; });
    p.addView(b);
  }
  private Button addActBtn(FrameLayout p, String s, int right, int bot, int w, int h, int col, int cmd) {
    Button b = new Button(this); b.setText(s); b.setTextColor(Color.WHITE); b.setTypeface(Typeface.DEFAULT_BOLD); b.setBackgroundColor(col);
    FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(w, h, Gravity.BOTTOM | Gravity.END); lp.setMargins(0, 0, right, bot); b.setLayoutParams(lp);
    b.setOnTouchListener((v, e) -> {
      int d = e.getActionMasked() == MotionEvent.ACTION_DOWN ? 1 : 0; int res = NativeAction(cmd, d);
      if (res == 1) playSFX("Common/Sound/ARMS", "WEAPON01.SAP"); else if (res == 2) playSFX("Common/Sound/ARMS", "WEAPON02.SAP");
      else if (res == 3) playSFX("Common/Sound/DOOR", "DOOR00.SAP"); else if (res == 4) playOriginalBGM("MAIN14.SAP"); else if (res == 5) playSFX("Common/Sound/CORE", "CORE01.SAP"); else if (res == 6) playSFX("Common/Sound/CORE", "CORE11.SAP"); else if (res == 6) playSFX("Common/Sound/CORE", "CORE11.SAP");
      return true;
    }); p.addView(b); return b;
  }
  private void startMode(int c) { NativeAction(1, c); menuOverlay.setVisibility(View.GONE); hudOverlay.setVisibility(View.VISIBLE); playSFX("Common/Sound/CORE", "CORE01.SAP"); playOriginalBGM("MAIN02.SAP"); }
}
