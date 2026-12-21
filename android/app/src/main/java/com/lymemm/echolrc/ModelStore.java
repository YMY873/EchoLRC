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
                note = "ONNX 模型（如 SenseVoice / Paraformer）；Android 当前内置 whisper.cpp 引擎，ONNX 模型需扩展引擎支持。";
            } else {
                tier = "其他";
                note = "未识别的模型文件，请确认是 ggml-*.bin 格式（whisper.cpp）。";
            }
        }
    }

    public static List<ModelEntry> list(Context context) {
        List<ModelEntry> out = new ArrayList<>();
        File[] files = modelsDir(context).listFiles();
        if (files == null) return out;
        for (File f : files) {
            if (!f.isFile()) continue;
            String lower = f.getName().toLowerCase();
            if (lower.endsWith(".bin") || lower.endsWith(".gguf") || lower.endsWith(".onnx")) {
                out.add(new ModelEntry(f));
            }
        }
        return out;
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
