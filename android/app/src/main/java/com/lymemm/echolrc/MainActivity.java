package com.lymemm.echolrc;

import android.app.AlertDialog;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.OpenableColumns;
import android.text.InputType;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.ListView;
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;

import androidx.activity.result.ActivityResultLauncher;
import androidx.activity.result.contract.ActivityResultContracts;
import androidx.annotation.Nullable;
import androidx.appcompat.app.AppCompatActivity;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.List;

/** EchoLRC Android 主界面：SAF 选音频/导入模型、参数选择、任务队列、前台服务识别与导出。 */
public class MainActivity extends AppCompatActivity {
    private static final String[] LANGUAGES = {"auto", "zh", "en", "yue", "ja", "ko"};
    private static final String[] FORMAT_LABELS = {"全部（LRC+SRT+VTT+TXT）", "LRC + SRT", "仅 LRC", "LRC + SRT + VTT", "TXT"};
    private static final String[] FORMAT_VALUES = {"lrc,srt,vtt,txt", "lrc,srt", "lrc", "lrc,srt,vtt", "txt"};

    private Spinner spinnerModel, spinnerLanguage, spinnerFormats;
    private CheckBox checkEmbed;
    private TextView textModelHint, textTaskHeader, textEmpty;
    private ListView listTasks;
    private Button btnStart, btnPause;
    private TaskAdapter adapter;
    private List<TaskModel> shown = new ArrayList<>();
    private List<ModelStore.ModelEntry> models = new ArrayList<>();

    private final BroadcastReceiver stateReceiver = new BroadcastReceiver() {
        @Override
        public void onReceive(Context context, Intent intent) {
            refreshUi();
        }
    };

    private final ActivityResultLauncher<String[]> audioPicker =
            registerForActivityResult(new ActivityResultContracts.OpenMultipleDocuments(), uris -> {
                if (uris == null || uris.isEmpty()) {
                    Toast.makeText(this, R.string.toast_no_files, Toast.LENGTH_SHORT).show();
                    return;
                }
                int added = 0;
                for (Uri uri : uris) {
                    String name = displayName(uri);
                    if (!isSupportedName(name)) {
                        Toast.makeText(MainActivity.this, "已跳过不支持的格式：" + name, Toast.LENGTH_SHORT).show();
                        continue;
                    }
                    try {
                        getContentResolver().takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
                    } catch (Exception ignored) {
                    }
                    RecognizeService.addTask(this, name, uri.toString());
                    ++added;
                }
                adapter.notifyDataSetChanged();
                refreshUi();
                if (added > 0) Toast.makeText(this, "已添加 " + added + " 个音频，点击“开始识别”", Toast.LENGTH_SHORT).show();
            });

    private final ActivityResultLauncher<String[]> modelPicker =
            registerForActivityResult(new ActivityResultContracts.OpenDocument(), uri -> {
                if (uri == null) return;
                String name = displayName(uri);
                String lower = name.toLowerCase();
                if (!(lower.endsWith(".bin") || lower.endsWith(".gguf") || lower.endsWith(".onnx"))) {
                    Toast.makeText(this, R.string.toast_import_failed, Toast.LENGTH_LONG).show();
                    return;
                }
                File tmp = new File(getCacheDir(), "import-model.tmp");
                try (InputStream in = getContentResolver().openInputStream(uri);
                     OutputStream out = new FileOutputStream(tmp)) {
                    if (in == null) throw new IllegalStateException("无法打开文件");
                    byte[] buf = new byte[1024 * 1024];
                    int n;
                    while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
                } catch (Exception e) {
                    AppLog.error("ui", "导入模型失败: " + e.getClass().getSimpleName() + ": " + e.getMessage());
                    Toast.makeText(this, R.string.toast_import_failed, Toast.LENGTH_LONG).show();
                    return;
                }
                // 用原始文件名保存到模型目录
                File dest = new File(ModelStore.modelsDir(this), name);
                if (!tmp.renameTo(dest)) {
                    try (InputStream in = new java.io.FileInputStream(tmp);
                         OutputStream out = new FileOutputStream(dest)) {
                        byte[] buf = new byte[1024 * 1024];
                        int n;
                        while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
                    } catch (Exception e) {
                        Toast.makeText(this, R.string.toast_import_failed, Toast.LENGTH_LONG).show();
                        return;
                    }
                    tmp.delete();
                }
                Toast.makeText(this, getString(R.string.toast_imported_model, name), Toast.LENGTH_LONG).show();
                loadModels();
            });

    private final ActivityResultLauncher<Uri> folderPicker =
            registerForActivityResult(new ActivityResultContracts.OpenDocumentTree(), treeUri -> {
                if (treeUri == null) return;
                exportSelectedTask(treeUri);
            });

    private long exportTaskId = -1;

    @Override
    protected void onCreate(@Nullable Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_main);
        AppLog.info("ui", "MainActivity 创建");

        spinnerModel = findViewById(R.id.spinnerModel);
        spinnerLanguage = findViewById(R.id.spinnerLanguage);
        spinnerFormats = findViewById(R.id.spinnerFormats);
        checkEmbed = findViewById(R.id.checkEmbed);
        textModelHint = findViewById(R.id.textModelHint);
        textTaskHeader = findViewById(R.id.textTaskHeader);
        textEmpty = findViewById(R.id.textEmpty);
        listTasks = findViewById(R.id.listTasks);
        btnStart = findViewById(R.id.btnStart);
        btnPause = findViewById(R.id.btnPause);

        ArrayAdapter<String> langAdapter = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item, LANGUAGES);
        langAdapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        spinnerLanguage.setAdapter(langAdapter);

        ArrayAdapter<String> fmtAdapter = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item, FORMAT_LABELS);
        fmtAdapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        spinnerFormats.setAdapter(fmtAdapter);

        adapter = new TaskAdapter(this, shown, new TaskAdapter.Listener() {
            @Override
            public void onEdit(TaskModel task) {
                if (task == null) { Toast.makeText(MainActivity.this, "任务不存在", Toast.LENGTH_SHORT).show(); return; }
                if (TaskModel.STATE_RUNNING.equals(task.state)) {
                    Toast.makeText(MainActivity.this, R.string.toast_task_running, Toast.LENGTH_SHORT).show();
                    return;
                }
                if (task.lrcText == null || task.lrcText.isEmpty()) {
                    Toast.makeText(MainActivity.this, "该任务还没有识别结果", Toast.LENGTH_SHORT).show();
                    return;
                }
                Intent i = new Intent(MainActivity.this, LyricsEditActivity.class);
                i.putExtra(LyricsEditActivity.EXTRA_TASK_ID, task.id);
                startActivity(i);
            }

            @Override
            public void onExport(TaskModel task) {
                if (!TaskModel.STATE_DONE.equals(task.state) && (task.lrcText == null || task.lrcText.isEmpty())) {
                    Toast.makeText(MainActivity.this, "该任务尚未识别完成", Toast.LENGTH_SHORT).show();
                    return;
                }
                exportTaskId = task.id;
                folderPicker.launch(null);
            }

            @Override
            public void onDelete(TaskModel task) {
                if (RecognizeService.removeTask(MainActivity.this, task.id)) refreshUi();
            }
        });
        listTasks.setAdapter(adapter);

        findViewById(R.id.btnAddAudio).setOnClickListener(v -> audioPicker.launch(new String[]{"audio/*"}));
        findViewById(R.id.btnImportModel).setOnClickListener(v -> modelPicker.launch(new String[]{"*/*"}));
        btnStart.setOnClickListener(v -> startRecognition());
        btnPause.setOnClickListener(v -> {
            if (RecognizeService.isPaused()) {
                RecognizeService.resumeService(this);
                Toast.makeText(this, R.string.toast_resumed, Toast.LENGTH_SHORT).show();
            } else {
                RecognizeService.pauseService(this);
                Toast.makeText(this, R.string.toast_paused, Toast.LENGTH_SHORT).show();
            }
            refreshUi();
        });
        findViewById(R.id.btnCancel).setOnClickListener(v -> {
            RecognizeService.cancelAll(this);
            refreshUi();
        });
        findViewById(R.id.btnClear).setOnClickListener(v -> new AlertDialog.Builder(this)
                .setTitle(R.string.clear_finished)
                .setMessage(R.string.toast_clear_confirm)
                .setPositiveButton(android.R.string.ok, (d, w) -> {
                    RecognizeService.clearFinished(this);
                    Toast.makeText(this, R.string.toast_clear_done, Toast.LENGTH_SHORT).show();
                    refreshUi();
                })
                .setNegativeButton(android.R.string.cancel, null)
                .show());

        // 首次启动：复制内置 tiny 模型（打包在 assets/models）
        new Thread(() -> {
            ModelStore.ensureBuiltinModel(getApplicationContext());
            runOnUiThread(this::loadModels);
        }, "echolrc-model-bootstrap").start();

        String advice = "设备建议：CPU " + Runtime.getRuntime().availableProcessors() + " 线程 · 推荐 tiny / base 轻量级或 small-Q5 均衡级（≤4GB 内存设备优先 tiny）；不推荐 large 系列，易内存不足。模型由你手动选择，程序不会自动联网下载。";
        ((TextView) findViewById(R.id.textDeviceAdvice)).setText(advice);
        textModelHint.setText(getString(R.string.model_hint_placeholder));
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
    }

    @Override
    protected void onResume() {
        super.onResume();
        IntentFilter filter = new IntentFilter(RecognizeService.ACTION_STATE);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            registerReceiver(stateReceiver, filter, RECEIVER_NOT_EXPORTED);
        } else {
            registerReceiver(stateReceiver, filter);
        }
        refreshUi();
    }

    @Override
    protected void onPause() {
        super.onPause();
        try {
            unregisterReceiver(stateReceiver);
        } catch (Exception ignored) {
        }
        syncOptions();
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        RecognizeService.clearFinished(getApplicationContext());
    }

    private boolean isSupportedName(String name) {
        String lower = name.toLowerCase();
        return lower.endsWith(".mp3") || lower.endsWith(".wav") || lower.endsWith(".flac") || lower.endsWith(".m4a");
    }

    private String displayName(Uri uri) {
        String name = null;
        try (android.database.Cursor cursor = getContentResolver().query(uri, null, null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) {
                int idx = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME);
                if (idx >= 0) name = cursor.getString(idx);
            }
        } catch (Exception ignored) {
        }
        if (name == null) {
            String last = uri.getLastPathSegment();
            name = last == null ? "audio" : last.substring(last.lastIndexOf('/') + 1);
        }
        return name;
    }

    private void loadModels() {
        models = ModelStore.list(this);
        List<String> labels = new ArrayList<>();
        for (ModelStore.ModelEntry m : models) {
            double mb = m.bytes / 1024.0 / 1024.0;
            labels.add(m.name + "  [" + m.tier + ", " + String.format(java.util.Locale.US, "%.0f", mb) + " MB]");
        }
        if (labels.isEmpty()) labels.add("（暂无模型，请点击“导入模型”）");
        ArrayAdapter<String> modelAdapter = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item, labels);
        modelAdapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        spinnerModel.setAdapter(modelAdapter);
        spinnerModel.setSelection(0);
        updateModelHint();
        spinnerModel.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener() {
            @Override
            public void onItemSelected(android.widget.AdapterView<?> parent, android.view.View view, int position, long id) {
                updateModelHint();
            }

            @Override
            public void onNothingSelected(android.widget.AdapterView<?> parent) {
            }
        });
        syncOptions();
    }

    private String selectedModelPath() {
        int pos = spinnerModel.getSelectedItemPosition();
        if (pos < 0 || pos >= models.size()) return "";
        return models.get(pos).file.getAbsolutePath();
    }

    private void updateModelHint() {
        int pos = spinnerModel.getSelectedItemPosition();
        if (pos >= 0 && pos < models.size()) {
            ModelStore.ModelEntry m = models.get(pos);
            textModelHint.setText(m.tier + " · " + m.note);
        } else {
            textModelHint.setText(R.string.model_hint_placeholder);
        }
    }

    private void syncOptions() {
        RecognizeService.TaskOptions o = new RecognizeService.TaskOptions();
        o.modelPath = selectedModelPath();
        o.language = String.valueOf(spinnerLanguage.getSelectedItem());
        o.threads = Math.max(1, Math.min(Runtime.getRuntime().availableProcessors(), 6));
        o.formats = FORMAT_VALUES[Math.max(0, spinnerFormats.getSelectedItemPosition())];
        o.embedMp3 = checkEmbed.isChecked();
        o.backup = true;
        RecognizeService.setOptions(o);
    }

    private void startRecognition() {
        Recognise: {
            syncOptions();
            RecognizeService.TaskOptions o = RecognizeService.getOptions();
            if (o.modelPath == null || o.modelPath.isEmpty()) {
                Toast.makeText(this, R.string.toast_no_model, Toast.LENGTH_LONG).show();
                break Recognise;
            }
            List<TaskModel> tasks = RecognizeService.snapshot(this);
            int pending = 0;
            for (TaskModel t : tasks) if (TaskModel.STATE_PENDING.equals(t.state)) ++pending;
            // 允许对已完成任务点击“开始识别”重试？仅重试失败任务
            if (pending == 0) {
                Toast.makeText(this, R.string.toast_no_tasks, Toast.LENGTH_LONG).show();
                break Recognise;
            }
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                // 通知权限为用户可选项，拒绝也不影响前台服务识别
                try {
                    requestPermissions(new String[]{android.Manifest.permission.POST_NOTIFICATIONS}, 7);
                } catch (Exception ignored) {
                }
            }
            RecognizeService.start(this);
            Toast.makeText(this, "开始离线识别：" + pending + " 个任务", Toast.LENGTH_SHORT).show();
            btnStart.postDelayed(this::refreshUi, 400);
        }
    }

    private void refreshUi() {
        if (isDestroyed()) return;
        List<TaskModel> tasks = RecognizeService.snapshot(this);
        shown.clear();
        shown.addAll(tasks);
        adapter.notifyDataSetChanged();
        boolean empty = tasks.isEmpty();
        textEmpty.setVisibility(empty ? android.view.View.VISIBLE : android.view.View.GONE);
        textTaskHeader.setText("任务队列 · 共 " + tasks.size() + " 个" + (RecognizeService.isRunning() ? " · 前台服务运行中" : ""));
        btnPause.setText(RecognizeService.isPaused() ? "继续" : "暂停");
        btnPause.setEnabled(RecognizeService.isRunning() || RecognizeService.isPaused());
        btnStart.setEnabled(true);
        adapter.notifyDataSetChanged();
    }

    /** 把任务的导出文件写入用户选择的 SAF 目录（LRC/SRT/VTT/TXT 以及可选的 MP3 内嵌副本）。 */
    private void exportSelectedTask(Uri treeUri) {
        TaskModel task = RecognizeService.findTask(this, exportTaskId);
        if (task == null) return;
        RecognizeService.TaskOptions o = RecognizeService.getOptions();
        // 按用户选择的格式重新写出到应用私有导出目录，再复制到 SAF 目录
        JSONObject exp = NativeCore.parseJson(NativeCore.exportFormats(task.lrcText, task.title, task.outputDir, o.formats, 0));
        if (!exp.optBoolean("ok", false)) {
            AppLog.error("ui", "导出任务失败: " + exp.optString("error", ""));
            Toast.makeText(MainActivity.this, getString(R.string.toast_export_failed, exp.optString("error", "")), Toast.LENGTH_LONG).show();
            return;
        }
        try {
            androidx.documentfile.provider.DocumentFile dir = androidx.documentfile.provider.DocumentFile.fromTreeUri(this, treeUri);
            if (dir == null) throw new IllegalStateException("无法打开目标文件夹");
            int count = 0;
            JSONArray files = exp.optJSONArray("files");
            for (int i = 0; files != null && i < files.length(); i++) {
                File src = new File(files.optString(i));
                if (!src.exists()) continue;
                String mime = src.getName().endsWith(".lrc") ? "text/plain" : src.getName().endsWith(".srt") ? "application/x-subrip" : src.getName().endsWith(".vtt") ? "text/vtt" : "text/plain";
                androidx.documentfile.provider.DocumentFile dest = dir.createFile(mime, src.getName());
                if (dest == null) continue;
                try (InputStream in = new java.io.FileInputStream(src); OutputStream out = getContentResolver().openOutputStream(dest.getUri())) {
                    if (out == null) continue;
                    byte[] buf = new byte[65536];
                    int n;
                    while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
                }
                ++count;
            }
            // 可选：MP3 内嵌歌词。写入私有目录副本并导出副本；是否覆盖原文件由用户自行操作（SAF 原件由用户决定）
            if (o.embedMp3 && task.isMp3 && task.mp3Path != null && !task.mp3Path.isEmpty()) {
                JSONObject emb = NativeCore.parseJson(NativeCore.writeMp3Lyrics(task.mp3Path, task.lrcText, true));
                if (emb.optBoolean("ok", false)) {
                    File mp3 = new File(task.mp3Path);
                    androidx.documentfile.provider.DocumentFile dest = dir.createFile("audio/mpeg", task.title + ".tagged.mp3");
                    if (dest != null) {
                        try (InputStream in = new java.io.FileInputStream(mp3); OutputStream out = getContentResolver().openOutputStream(dest.getUri())) {
                            if (out != null) {
                                byte[] buf = new byte[1024 * 1024];
                                int n;
                                while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
                            }
                        }
                        ++count;
                    }
                }
            }
            Toast.makeText(this, getString(R.string.toast_export_done, count), Toast.LENGTH_LONG).show();
            AppLog.info("ui", "导出任务 #" + task.id + " 到文件夹完成，文件数=" + count);
            AppLog.syncToDownload(this);
        } catch (Exception e) {
            AppLog.error("ui", "导出任务失败: " + e.getClass().getSimpleName() + ": " + e.getMessage());
            Toast.makeText(this, getString(R.string.toast_export_failed, String.valueOf(e.getMessage())), Toast.LENGTH_LONG).show();
            AppLog.syncToDownload(this);
        }
    }
}
