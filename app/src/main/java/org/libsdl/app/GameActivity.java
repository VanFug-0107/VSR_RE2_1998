package org.libsdl.app;

import android.app.Activity;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Rect;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.FrameLayout;

public class GameActivity extends Activity {
    static {
        System.loadLibrary("main");
    }

    public static native String NativeInit(String dataPath);
    public static native void NativeRender(int[] pixels, int w, int h);

    private static class RenderView extends View {
        private final int W = 320;
        private final int H = 240;
        private final int[] pixels = new int[W * H];
        private final Bitmap bmp = Bitmap.createBitmap(W, H, Bitmap.Config.ARGB_8888);
        private final Paint paint = new Paint();
        private final Rect dst = new Rect();
        private final String status;

        public RenderView(Context ctx, String dataPath) {
            super(ctx);
            status = NativeInit(dataPath);
            paint.setColor(Color.WHITE);
            paint.setTextSize(30);
            paint.setAntiAlias(true);
            paint.setShadowLayer(4, 2, 2, Color.BLACK);
        }

        @Override
        protected void onDraw(Canvas canvas) {
            NativeRender(pixels, W, H);
            bmp.setPixels(pixels, 0, W, 0, 0, W, H);
            dst.set(0, 0, getWidth(), getHeight());
            canvas.drawBitmap(bmp, null, dst, null);

            String[] lines = status.split("\n");
            for (int i = 0; i < lines.length; i++) {
                canvas.drawText(lines[i], 32, 64 + i * 42, paint);
            }
            postInvalidateDelayed(16);
        }
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        String dataPath = getIntent().getStringExtra("data_path");
        if (dataPath == null) dataPath = "/sdcard/VSR_RE2_1998/data";

        FrameLayout root = new FrameLayout(this);
        root.addView(new RenderView(this, dataPath));

        Button exitBtn = new Button(this);
        exitBtn.setText("EXIT");
        exitBtn.setTextSize(12);
        exitBtn.setTextColor(Color.WHITE);
        exitBtn.setBackgroundColor(Color.argb(190, 190, 20, 20));
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(160, 80, Gravity.TOP | Gravity.END);
        lp.setMargins(0, 20, 20, 0);
        exitBtn.setLayoutParams(lp);
        exitBtn.setOnClickListener(v -> finish());
        root.addView(exitBtn);

        setContentView(root);
    }
}
