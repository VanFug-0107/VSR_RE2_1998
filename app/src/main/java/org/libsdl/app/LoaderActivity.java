package org.libsdl.app;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Color;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.os.Handler;
import android.provider.Settings;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.io.File;
import java.io.FileOutputStream;

public class LoaderActivity extends Activity {
    private TextView statusText;
    private TextView subText;
    private Button permBtn;
    private Handler handler = new Handler();
    private boolean launched = false;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setGravity(Gravity.CENTER);
        root.setBackgroundColor(Color.BLACK);
        root.setPadding(50, 40, 50, 40);

        TextView title = new TextView(this);
        title.setText("VSR_RE2_1998 v0.1\n");
        title.setTextSize(30);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        title.setTextColor(Color.RED);
        title.setGravity(Gravity.CENTER);
        root.addView(title);

        statusText = new TextView(this);
        statusText.setText("LOADING...");
        statusText.setTextSize(18);
        statusText.setTextColor(Color.WHITE);
        statusText.setGravity(Gravity.CENTER);
        root.addView(statusText);

        subText = new TextView(this);
        subText.setText("Checking root folder...\n");
        subText.setTextSize(14);
        subText.setTextColor(Color.LTGRAY);
        subText.setGravity(Gravity.CENTER);
        root.addView(subText);

        permBtn = new Button(this);
        permBtn.setText("GRANT STORAGE ACCESS");
        permBtn.setVisibility(View.GONE);
        permBtn.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                if (Build.VERSION.SDK_INT >= 30) {
                    try {
                        Intent i = new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION);
                        i.setData(Uri.parse("package:" + getPackageName()));
                        startActivity(i);
                    } catch (Exception e) {
                        startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
                    }
                }
            }
        });
        root.addView(permBtn);

        setContentView(root);
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (!launched) {
            handler.postDelayed(new Runnable() {
                @Override
                public void run() {
                    scanAndStart();
                }
            }, 500);
        }
    }

    private void scanAndStart() {
        if (Build.VERSION.SDK_INT >= 30 && !Environment.isExternalStorageManager()) {
            statusText.setText("PERMISSION REQUIRED");
            subText.setText("Tap button below and allow All Files Access\n");
            permBtn.setVisibility(View.VISIBLE);
            return;
        }

        permBtn.setVisibility(View.GONE);
        statusText.setText("LOADING GAME DATA...");

        File root = Environment.getExternalStorageDirectory();
        String[] paths = new String[] {
            root + "/VSR_RE2_1998/data",
            root + "/VSR_RE2_1998",
            root + "/Download/VSR_RE2_1998/data"
        };

        String found = null;
        for (int i = 0; i < paths.length; i++) {
            File c = new File(paths[i], "Common");
            File p = new File(paths[i], "Pl0");
            if (c.exists() && p.exists()) {
                found = paths[i];
                break;
            }
        }

        if (found == null) {
            statusText.setText("FOLDER NOT FOUND");
            subText.setText("Put Common, Pl0, Pl1 in:\n" + root + "/VSR_RE2_1998/data/\n");
            handler.postDelayed(new Runnable() {
                @Override
                public void run() {
                    scanAndStart();
                }
            }, 2000);
            return;
        }

        try {
            try {
            File shDir = new File(root, "VSR_RE2_1998/shader");
            shDir.mkdirs();
            for (String fn : new String[]{"openbiohazard2.vert", "openbiohazard2.frag"}) {
                java.io.InputStream is = getAssets().open("shader/" + fn);
                FileOutputStream fos = new FileOutputStream(new File(shDir, fn));
                byte[] buf = new byte[4096];
                int r;
                while ((r = is.read(buf)) != -1) fos.write(buf, 0, r);
                fos.close();
                is.close();
            }
        } catch (Exception ignored) {}
        FileOutputStream fos = new FileOutputStream(new File(getFilesDir(), "data_path.txt"));
            fos.write(found.getBytes());
            fos.close();
        } catch (Exception ignored) {}

        statusText.setText("STARTING ENGINE...");
        subText.setText("Loaded: " + found);
        launched = true;

        handler.postDelayed(new Runnable() {
            @Override
            public void run() {
                try { startActivity(new Intent(LoaderActivity.this, Class.forName("org.libsdl.app.SDLActivity"))); } catch (Exception ignored) {}
                finish();
            }
        }, 600);
    }
}
