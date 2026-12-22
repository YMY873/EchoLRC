package com.lymemm.echolrc;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.os.Build;
import android.os.Bundle;
import android.text.InputType;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;

import androidx.annotation.Nullable;
import androidx.appcompat.app.AppCompatActivity;

import org.json.JSONObject;

import java.util.ArrayList;
import java.util.List;

/** 歌词校对界面：逐句编辑时间与文本，保存后重新导出并写入 MP3 歌词标签。 */
public class LyricsEditActivity extends AppCompatActivity {
    @Override
    protected void attachBaseContext(android.content.Context newBase) {
        super.attachBaseContext(Prefs.ui(newBase));
    }

    public static final String EXTRA_TASK_ID = "taskId";

    private static class Row {
        EditText time;
        EditText text;
    }

    private long taskId;
    private final List<Row> rows = new ArrayList<>();
    private LinearLayout listLayout;
    private TextView header;
    private BroadcastReceiver receiver;

    @Override
    protected void onCreate(@Nullable Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_lyrics_edit);
        taskId = getIntent().getLongExtra(EXTRA_TASK_ID, -1);
        listLayout = findViewById(R.id.editList);
        header = findViewById(R.id.editHeader);
        Button addRow = findViewById(R.id.btnAddRow);
        Button save = findViewById(R.id.btnSave);
        Button cancel = findViewById(R.id.btnCancelEdit);
        TextView hint = findViewById(R.id.editHint);
        hint.setText(R.string.editor_hint);
        addRow.setOnClickListener(v -> addRow("0:00.00", ""));
        cancel.setOnClickListener(v -> finish());
        save.setOnClickListener(v -> saveAndFinish());
        loadRows();
        receiver = new BroadcastReceiver() {
            @Override
            public void onReceive(Context context, Intent intent) {
                // 后台状态刷新不影响正在编辑的内容
            }
        };
    }

    @Override
    protected void onResume() {
        super.onResume();
        try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) registerReceiver(receiver, new IntentFilter(RecognizeService.ACTION_STATE), RECEIVER_NOT_EXPORTED);
            else registerReceiver(receiver, new IntentFilter(RecognizeService.ACTION_STATE));
        } catch (Exception ignored) {
        }
    }

    @Override
    protected void onPause() {
        super.onPause();
        try {
            unregisterReceiver(receiver);
        } catch (Exception ignored) {
        }
    }

    private void loadRows() {
        TaskModel task = RecognizeService.findTask(this, taskId);
        if (task == null) return;
        header.setText(task.displayName + Prefs.msg(this,"  ·  共 ") + LrcUtils.parseLrc(task.lrcText).size() + Prefs.msg(this," 句"));
        listLayout.removeAllViews();
        rows.clear();
        // 解析每行原始 LRC（保留时间精度）
        String lrc = task.lrcText == null ? "" : task.lrcText;
        for (String raw : lrc.split("\n")) {
            String line = raw.trim();
            if (line.isEmpty() || line.startsWith("[ti:") || line.startsWith("[ar:") || line.startsWith("[al:]") || line.startsWith("[by:")) continue;
            int close = line.indexOf(']');
            if (close < 0 || !line.startsWith("[")) continue;
            String time = line.substring(1, close).trim();
            String text = line.substring(close + 1).trim();
            addRow(time, text);
        }
        if (rows.isEmpty()) addRow("0:00.00", "");
        TextView note = findViewById(R.id.editEmbedNote);
        RecognizeService.TaskOptions o = RecognizeService.getOptions();
        if (o.embedUslt || o.embedSylt) {
            note.setVisibility(android.view.View.VISIBLE);
            if (!task.isMp3) note.setText(getString(R.string.editor_no_mp3, task.displayName));
            else note.setText(R.string.editor_embed_note);
        } else {
            note.setVisibility(android.view.View.GONE);
        }
    }

    private void addRow(String time, String text) {
        LinearLayout container = new LinearLayout(this);
        container.setOrientation(LinearLayout.HORIZONTAL);
        container.setPadding(0, 6, 0, 6);
        EditText etTime = new EditText(this);
        etTime.setText(time);
        etTime.setTextColor(0xFF8FB8FF);
        etTime.setTextSize(13);
        etTime.setBackgroundResource(R.drawable.bg_input);
        etTime.setPadding(14, 14, 14, 14);
        etTime.setInputType(InputType.TYPE_CLASS_TEXT);
        etTime.setHint("0:00.00");
        LinearLayout.LayoutParams lpTime = new LinearLayout.LayoutParams(dp(86), ViewGroup.LayoutParams.WRAP_CONTENT);
        lpTime.setMargins(0, 0, dp(8), 0);
        container.addView(etTime, lpTime);

        EditText etText = new EditText(this);
        etText.setText(text);
        etText.setTextColor(0xFFE9F0FB);
        etText.setTextSize(14);
        etText.setBackgroundResource(R.drawable.bg_input);
        etText.setPadding(14, 14, 14, 14);
        etText.setHint(Prefs.msg(this,"歌词文本"));
        etText.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_MULTI_LINE);
        etText.setMaxLines(3);
        LinearLayout.LayoutParams lpText = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
        container.addView(etText, lpText);

        Button remove = new Button(this);
        remove.setText("−");
        remove.setTextSize(18);
        remove.setBackgroundResource(R.drawable.bg_button_outline);
        remove.setTextColor(0xFFFF8A8A);
        remove.setOnClickListener(v -> {
            listLayout.removeView(container);
            rows.removeIf(r -> r.time == etTime);
        });
        LinearLayout.LayoutParams lpBtn = new LinearLayout.LayoutParams(dp(44), dp(48));
        lpBtn.setMargins(dp(6), 0, 0, 0);
        container.addView(remove, lpBtn);
        Row row = new Row();
        row.time = etTime;
        row.text = etText;
        rows.add(row);
        listLayout.addView(container);
    }

    private int dp(int v) { return Math.round(v * getResources().getDisplayMetrics().density); }

    private void saveAndFinish() {
        // 读回每行 EditText 文本（容器中的实际值就是对象本身，无需额外查找）
        TaskModel task = RecognizeService.findTask(this, taskId);
        if (task == null) { finish(); return; }
        List<LrcUtils.Segment> segments = new ArrayList<>();
        for (Row row : rows) {
            String text = row.text.getText().toString().trim();
            if (text.isEmpty()) continue;
            String ts = row.time.getText().toString().trim().replace("[", "").replace("]", "");
            Double t = LrcUtils.parseTime(ts);
            if (t == null || t < 0) {
                Toast.makeText(this, Prefs.msg(this,"时间格式不正确：") + ts + Prefs.msg(this,"（应为 mm:ss.xx 或 hh:mm:ss）"), Toast.LENGTH_LONG).show();
                return;
            }
            segments.add(new LrcUtils.Segment(t, 0, text));
        }
        if (segments.isEmpty()) {
            Toast.makeText(this, Prefs.msg(this,"至少保留一句歌词"), Toast.LENGTH_SHORT).show();
            return;
        }
        segments.sort((a, b) -> Double.compare(a.start, b.start));
        for (int i = 0; i < segments.size(); i++) {
            LrcUtils.Segment s = segments.get(i);
            if (i + 1 < segments.size() && segments.get(i + 1).start > s.start) s.end = segments.get(i + 1).start;
            else s.end = s.start + 5.0;
        }
        String lrc = LrcUtils.toLrc(segments, task.title);
        RecognizeService.TaskOptions o = RecognizeService.getOptions();
        boolean ok = RecognizeService.updateLrcAndExport(this, taskId, lrc);
        String embedError = RecognizeService.embedErrorOf(this, taskId);
        if (ok) {
            Toast.makeText(this, R.string.toast_saved, Toast.LENGTH_SHORT).show();
        } else if (!embedError.isEmpty()) {
            Toast.makeText(this, getString(R.string.toast_embed_failed, embedError), Toast.LENGTH_LONG).show();
        } else {
            Toast.makeText(this, Prefs.msg(this,"保存失败"), Toast.LENGTH_LONG).show();
        }
        finish();
    }
}
