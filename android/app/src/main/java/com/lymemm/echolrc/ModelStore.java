package com.lymemm.echolrc;

import android.content.Context;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.List;

/** 本地模型管理：应用私有目录保存用户导入的模型，首次运行从 APK assets 复制内置 tiny 模型。 */
public final class ModelStore {
    private ModelStore() {}

    public static File modelsDir(Context context) {
        File dir = new File(context.getFilesDir(), "models");
        if (!dir.exists()) dir.mkdirs();
        return dir;
    }

    public static File workDir(Context context) {
        File dir = new File(context.getFilesDir(), "work");
        if (!dir.exists()) dir.mkdirs();
        return dir;
    }

    public static File outputDir(Context context) {
        File dir = new File(context.getFilesDir(), "output");
        if (!dir.exists()) dir.mkdirs();
        return dir;
    }

    /** 首次启动时从 assets/models 复制内置基础模型（若已被用户删除则不重复复制）。 */
    public static File ensureBuiltinModel(Context context) {
        File dest = new File(modelsDir(context), "ggml-tiny-q5_1.bin");
        if (dest.exists() && dest.length() > 1024 * 1024) return dest;
        File marker = new File(context.getFilesDir(), ".builtin_model_installed");
        if (marker.exists()) return null;  // 用户主动删除内置模型后不再恢复
        try (InputStream in = context.getAssets().open("models/ggml-tiny-q5_1.bin");
             OutputStream out = new FileOutputStream(dest)) {
            byte[] buf = new byte[1024 * 1024];
            int n;
            while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
            marker.createNewFile();
            return dest;
        } catch (Exception e) {
            if (dest.exists()) dest.delete();
            return null;
        }
    }

    public static class ModelEntry {
        public File file;
        public String name;
        public String tier;
        public String note;
        public String engine = "whisper.cpp";
        public long bytes;

        public ModelEntry(File file) {
            this.file = file;
            this.name = file.getName();
            this.bytes = file.length();
            String lower = name.toLowerCase();
            if (lower.contains("large")) {
                tier = "高精度级（不推荐移动端）";
                note = "large 系列：仅建议桌面高配设备；手机端可能内存不足，不作推荐。";
            } else if (lower.contains("medium")) {
                tier = "均衡级";
                note = "medium：质量较好，低配手机可能较慢。";
            } else if (lower.contains("small")) {
                tier = "均衡级";
                note = "small：推荐手机使用 Q5/Q8 量化版本。";
            } else if (lower.contains("base")) {
                tier = "轻量级";
                note = "base：老旧设备可用。";
            } else if (lower.contains("tiny")) {
                tier = "轻量级";
                note = "tiny：内置默认模型，速度最快，适合快速预览。";
            } else if (lower.endsWith(".onnx")) {
                tier = "中文专属 / 其他";
                note = "ONNX 模型（如 SenseVoice / Paraformer）；请通过 Release 模型包 ZIP 导入完整模型目录。";
            } else {
                tier = "其他";
                note = "未识别的模型文件，请确认是 ggml-*.bin 格式（whisper.cpp）。";
            }
        }

        public ModelEntry(File dir, boolean directoryModel) {
            this.file = dir;
            this.name = dir.getName();
            this.bytes = dirSize(dir);
            String lower = name.toLowerCase();
            if (directoryModel && new File(dir, "model.bin").isFile()) {
                engine = "faster-whisper";
                tier = lower.contains("large") ? "高精度级（桌面）" : "均衡级";
                note = "faster-whisper CTranslate2 模型目录（仅 Windows/Linux 桌面端支持）。";
            } else if (directoryModel) {
                engine = "sherpa-onnx";
                tier = (lower.contains("sense") || lower.contains("paraformer")) ? "中文专属" : "均衡级";
                note = "sherpa-onnx 内置引擎模型目录（SenseVoice / Paraformer / Whisper ONNX），完全离线。";
            } else {
                tier = "其他";
                note = "模型目录。";
            }
        }

        static long dirSize(File dir) {
            long total = 0;
            File[] files = dir.listFiles();
            if (files == null) return 0;
            for (File f : files) total += f.isDirectory() ? dirSize(f) : f.length();
            return total;
        }
    }

    public static List<ModelEntry> list(Context context) {
        List<ModelEntry> out = new ArrayList<>();
        File[] files = modelsDir(context).listFiles();
        if (files == null) return out;
        collect(modelsDir(context), out, 0);
        return out;
    }

    private static void collect(File dir, List<ModelEntry> out, int depth) {
        File[] files = dir.listFiles();
        if (files == null || depth > 3) return;
        for (File f : files) {
            if (f.isDirectory()) {
                boolean dirModel = new File(f, "model.bin").isFile() || new File(f, "tokens.txt").isFile()
                        || new File(f, "base-encoder.onnx").isFile() || new File(f, "base-encoder.int8.onnx").isFile();
                if (dirModel) {
                    out.add(new ModelEntry(f, true));
                } else {
                    collect(f, out, depth + 1);
                }
                continue;
            }
            if (!f.isFile()) continue;
            String lower = f.getName().toLowerCase();
            if (lower.equals("config.json") || lower.equals("tokenizer.json") || lower.equals("vocabulary.txt")
                    || lower.equals("preprocessor_config.json") || lower.equals("tokens.txt") || lower.endsWith("-tokens.txt")) continue;
            if (lower.endsWith(".bin") || lower.endsWith(".gguf") || lower.endsWith(".onnx")) {
                out.add(new ModelEntry(f));
            }
        }
    }

    /** 将外部文件（经 SAF 打开后复制到私有目录的临时文件）导入模型目录。 */
    public static File importFrom(File source, Context context) {
        File dest = new File(modelsDir(context), source.getName());
        if (source.getAbsolutePath().equals(dest.getAbsolutePath())) return dest;
        try (InputStream in = new java.io.FileInputStream(source);
             OutputStream out = new FileOutputStream(dest)) {
            byte[] buf = new byte[1024 * 1024];
            int n;
            while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
            return dest;
        } catch (Exception e) {
            return null;
        }
    }
}
