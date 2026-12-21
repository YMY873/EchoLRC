package com.lymemm.echolrc;

import org.json.JSONArray;
import org.json.JSONObject;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/** LRC 文本工具：在 JNI 识别结果（JSON 分段）与标准 LRC 文本之间转换。 */
public final class LrcUtils {
    private LrcUtils() {}

    public static class Segment {
        public double start;
        public double end;
        public String text;

        public Segment(double start, double end, String text) {
            this.start = start;
            this.end = end;
            this.text = text;
        }
    }

    public static List<Segment> fromJson(JSONArray segments) {
        List<Segment> list = new ArrayList<>();
        if (segments == null) return list;
        for (int i = 0; i < segments.length(); i++) {
            JSONObject o = segments.optJSONObject(i);
            if (o == null) continue;
            String text = o.optString("text", "").trim();
            if (text.isEmpty()) continue;
            list.add(new Segment(o.optDouble("start", 0), o.optDouble("end", 0), text));
        }
        return list;
    }

    public static String formatTimestamp(double seconds) {
        if (seconds < 0) seconds = 0;
        long cs = Math.round(seconds * 100.0);
        long mm = cs / 6000;
        long ss = (cs / 100) % 60;
        long frac = cs % 100;
        return String.format(Locale.US, "[%02d:%02d.%02d]", mm, ss, frac);
    }

    /** 生成标准 LRC。 */
    public static String toLrc(List<Segment> segments, String title) {
        StringBuilder sb = new StringBuilder();
        if (title != null && !title.isEmpty()) {
            sb.append("[ti:").append(title).append("]\n");
        }
        sb.append("[by:EchoLRC]\n");
        for (Segment s : segments) {
            String text = s.text.replace("\r", " ").replace("\n", " ").trim();
            if (text.isEmpty()) continue;
            sb.append(formatTimestamp(s.start)).append(text).append('\n');
        }
        return sb.toString();
    }

    /** 解析 LRC（[mm:ss.xx] 或 [mm:ss:xx] / [hh:mm:ss.xxx]）。 */
    public static List<Segment> parseLrc(String lrc) {
        List<Segment> list = new ArrayList<>();
        if (lrc == null) return list;
        for (String raw : lrc.split("\n")) {
            String line = raw.trim();
            List<Double> times = new ArrayList<>();
            int idx = 0;
            while (idx < line.length() && line.charAt(idx) == '[') {
                int close = line.indexOf(']', idx);
                if (close < 0) break;
                String tag = line.substring(idx + 1, close);
                Double t = parseTime(tag);
                if (t == null) break;
                times.add(t);
                idx = close + 1;
            }
            if (times.isEmpty()) continue;
            String text = line.substring(idx).trim();
            if (text.isEmpty()) continue;
            for (double t : times) list.add(new Segment(t, t, text));
        }
        // 依据下一句起点推断结束时间
        for (int i = 0; i < list.size(); i++) {
            Segment s = list.get(i);
            if (i + 1 < list.size() && list.get(i + 1).start > s.start) {
                s.end = list.get(i + 1).start;
            } else if (s.end <= s.start) {
                s.end = s.start + 5.0;
            }
        }
        return list;
    }

    public static Double parseTime(String tag) {
        String[] parts = tag.trim().split(":");
        try {
            if (parts.length == 2) {
                double m = Double.parseDouble(parts[0]);
                double s = Double.parseDouble(parts[1]);
                return m * 60 + s;
            }
            if (parts.length == 3) {
                // mm:ss:xx 或 hh:mm:ss(.xxx)
                double a = Double.parseDouble(parts[0]);
                double b = Double.parseDouble(parts[1]);
                double c = Double.parseDouble(parts[2]);
                if (c >= 1000) return a * 3600 + b * 60 + c;
                // 旧式 LRC 百分秒
                return a * 60 + b + c / 100.0;
            }
        } catch (Exception e) {
            return null;
        }
        return null;
    }

    public static String formatClock(double seconds) {
        if (seconds < 0) seconds = 0;
        int total = (int) Math.floor(seconds);
        int ms = (int) Math.round((seconds - total) * 10) % 10;
        return String.format(Locale.US, "%02d:%02d.%d", total / 60, total % 60, ms);
    }

    /** 去掉文件名中的非法字符。 */
    public static String sanitizeFileName(String name) {
        if (name == null) return "audio";
        int dot = name.lastIndexOf('.');
        String stem = dot > 0 ? name.substring(0, dot) : name;
        return stem.replaceAll("[\\\\/:*?\"<>|]", "_");
    }
}
