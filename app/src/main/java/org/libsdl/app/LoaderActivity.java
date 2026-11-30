package org.libsdl.app;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.DocumentsContract;
import android.provider.Settings;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.io.File;

public class LoaderActivity extends Activity {
    private static final int REQ_PICK_FOLDER = 1001;
    private TextView permStatusText;
    private TextView pathText;
    private TextView infoText;
    private Button permBtn;
    private Button pickBtn;
    private Button launchBtn;
    private SharedPreferences prefs;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        prefs = getSharedPreferences("vsr_re2_prefs", MODE_PRIVATE);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setGravity(Gravity.CENTER);
        root.setBackgroundColor(Color.parseColor("#08080A"));
        root.setPadding(48, 36, 48, 36);

        TextView tag = new TextView(this);
        tag.setText("SURVIVAL HORROR NATIVE PORT  •  ARM64");
        tag.setTextSize(11);
        tag.setTextColor(Color.parseColor("#8E8E93"));
        tag.setGravity(Gravity.CENTER);
        root.addView(tag);

        TextView title = new TextView(this);
        title.setText("VSR_RE2_1998");
        title.setTextSize(34);
        title.setTypeface(Typeface.DEFAULT_BOLD);
        title.setTextColor(Color.parseColor("#E51919"));
        title.setGravity(Gravity.CENTER);
        title.setPadding(0, 6, 0, 2);
        root.addView(title);

        TextView sub = new TextView(this);
        sub.setText("VERSION 7.0.0  •  BY VANFUG");
        sub.setTextSize(12);
        sub.setTextColor(Color.parseColor("#D1D1D6"));
        sub.setGravity(Gravity.CENTER);
        sub.setPadding(0, 0, 0, 28);
        root.addView(sub);

        LinearLayout card = new LinearLayout(this);
        card.setOrientation(LinearLayout.VERTICAL);
        card.setPadding(36, 28, 36, 28);
        GradientDrawable cardBg = new GradientDrawable();
        cardBg.setColor(Color.parseColor("#121216"));
        cardBg.setCornerRadius(24);
        cardBg.setStroke(2, Color.parseColor("#3A1215"));
        card.setBackground(cardBg);
        LinearLayout.LayoutParams cardLp = new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT,
            LinearLayout.LayoutParams.WRAP_CONTENT
        );
        cardLp.setMargins(0, 0, 0, 28);
        card.setLayoutParams(cardLp);

        permStatusText = new TextView(this);
        permStatusText.setTextSize(13);
        permStatusText.setTypeface(Typeface.DEFAULT_BOLD);
        card.addView(permStatusText);

        pathText = new TextView(this);
        pathText.setTextSize(13);
        pathText.setTextColor(Color.parseColor("#E5E5EA"));
        pathText.setPadding(0, 14, 0, 8);
        card.addView(pathText);

        infoText = new TextView(this);
        infoText.setTextSize(12);
        infoText.setTextColor(Color.parseColor("#98989D"));
        card.addView(infoText);

        root.addView(card);

        permBtn = makeButton("1. GRANT STORAGE ACCESS", "#3A1C1E", "#FF453A");
        permBtn.setOnClickListener(v -> requestAllFiles());
        root.addView(permBtn);

        pickBtn = makeButton("SELECT GAME FOLDER", "#C61A1A", "#FFFFFF");
        pickBtn.setOnClickListener(v -> openFolderPicker());
        root.addView(pickBtn);

        launchBtn = makeButton("LAUNCH GAME NOW", "#1E7E34", "#FFFFFF");
        launchBtn.setOnClickListener(v -> {
            String saved = prefs.getString("game_data_path", "");
            if (!saved.isEmpty()) startGame(saved);
        });
        root.addView(launchBtn);

        setContentView(root);
    }

    private Button makeButton(String text, String bgHex, String textHex) {
        Button b = new Button(this);
        b.setText(text);
        b.setTextSize(14);
        b.setTypeface(Typeface.DEFAULT_BOLD);
        b.setTextColor(Color.parseColor(textHex));
        GradientDrawable gd = new GradientDrawable();
        gd.setColor(Color.parseColor(bgHex));
        gd.setCornerRadius(18);
        b.setBackground(gd);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, 115
        );
        lp.setMargins(0, 10, 0, 10);
        b.setLayoutParams(lp);
        return b;
    }

    @Override
    protected void onResume() {
        super.onResume();
        refreshUI();
    }

    private boolean hasStorageAccess() {
        if (Build.VERSION.SDK_INT >= 30) {
            return Environment.isExternalStorageManager();
        }
        return true;
    }

    private void refreshUI() {
        boolean granted = hasStorageAccess();
        if (granted) {
            permStatusText.setText("● STORAGE ACCESS: GRANTED");
            permStatusText.setTextColor(Color.parseColor("#32D74B"));
            permBtn.setVisibility(View.GONE);
        } else {
            permStatusText.setText("● STORAGE ACCESS: REQUIRED");
            permStatusText.setTextColor(Color.parseColor("#FF453A"));
            permBtn.setVisibility(View.VISIBLE);
        }

        String saved = prefs.getString("game_data_path", "");
        if (saved.isEmpty()) {
            pathText.setText("Folder: Not selected yet");
            infoText.setText("Tap 'SELECT GAME FOLDER' and choose your RE2 data directory (containing Common, Pl0, Pl1).");
            pickBtn.setText("SELECT GAME FOLDER");
            launchBtn.setVisibility(View.GONE);
        } else {
            pathText.setText("Folder: " + saved);
            infoText.setText("Ready to start native C++ engine.");
            pickBtn.setText("CHANGE GAME FOLDER");
            launchBtn.setVisibility(granted ? View.VISIBLE : View.GONE);
        }
    }

    private void requestAllFiles() {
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

    private void openFolderPicker() {
        if (!hasStorageAccess()) {
            requestAllFiles();
            return;
        }
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
        startActivityForResult(intent, REQ_PICK_FOLDER);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQ_PICK_FOLDER && resultCode == RESULT_OK && data != null && data.getData() != null) {
            String resolved = resolveTreeUri(data.getData());
            String validDataDir = findValidDataDir(resolved);
            if (validDataDir != null) {
                prefs.edit().putString("game_data_path", validDataDir).apply();
                refreshUI();
                startGame(validDataDir);
            } else {
                pathText.setText("Selected: " + resolved);
                infoText.setText("ERROR: 'Common' folder not found inside! Please select the folder containing Common, Pl0, Pl1.");
                infoText.setTextColor(Color.parseColor("#FF453A"));
            }
        }
    }

    private String resolveTreeUri(Uri uri) {
        try {
            String docId = DocumentsContract.getTreeDocumentId(uri);
            String[] parts = docId.split(":");
            String base = Environment.getExternalStorageDirectory().getAbsolutePath();
            if (parts.length > 1 && !parts[1].isEmpty()) {
                return base + "/" + parts[1];
            }
            return base;
        } catch (Exception e) {
            return Environment.getExternalStorageDirectory().getAbsolutePath();
        }
    }

    private String findValidDataDir(String path) {
        File dir = new File(path);
        if (hasCommon(dir)) return dir.getAbsolutePath();
        File subData = new File(dir, "data");
        if (hasCommon(subData)) return subData.getAbsolutePath();
        File subDataUpper = new File(dir, "DATA");
        if (hasCommon(subDataUpper)) return subDataUpper.getAbsolutePath();
        return null;
    }

    private boolean hasCommon(File dir) {
        if (!dir.exists() || !dir.isDirectory()) return false;
        return new File(dir, "Common").isDirectory()
            || new File(dir, "COMMON").isDirectory()
            || new File(dir, "common").isDirectory();
    }

    private void startGame(String dataPath) {
        Intent i = new Intent(this, GameActivity.class);
        i.putExtra("data_path", dataPath);
        startActivity(i);
    }
}
