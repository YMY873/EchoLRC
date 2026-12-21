package com.lymemm.echolrc;

import java.io.File;
import java.io.RandomAccessFile;

/** 读取标准 16-bit PCM WAV 时长（供 Android 任务列表显示，无需 JNI）。 */
public final class WavInfo {
    private WavInfo() {}

    public static double durationSeconds(File wav) {
        if (wav == null || !wav.exists()) return 0;
        try (RandomAccessFile raf = new RandomAccessFile(wav, "r")) {
            byte[] hdr = new byte[12];
            raf.readFully(hdr);
            if (hdr[0] != 'R' || hdr[1] != 'I' || hdr[2] != 'F' || hdr[3] != 'F') return 0;
            long byteRate = 32000;
            long dataSize = 0;
            while (raf.getFilePointer() + 8 <= raf.length()) {
                byte[] id = new byte[4];
                raf.readFully(id);
                int size = Integer.reverseBytes(raf.readInt());
                String sid = new String(id, "US-ASCII");
                if (sid.equals("fmt ")) {
                    byte[] fmt = new byte[Math.min(size, 16)];
                    raf.readFully(fmt);
                    byteRate = (fmt[8] & 0xffL) | ((fmt[9] & 0xffL) << 8) | ((fmt[10] & 0xffL) << 16) | ((fmt[11] & 0xffL) << 24);
                    if (size > 16) raf.skipBytes(size - 16);
                } else if (sid.equals("data")) {
                    long remain = raf.length() - raf.getFilePointer();
                    dataSize = size == 0 || size > remain ? remain : size;
                    break;
                } else {
                    raf.seek(raf.getFilePointer() + size + (size & 1));
                }
            }
            if (byteRate <= 0) byteRate = 32000;
            return (double) dataSize / byteRate;
        } catch (Exception e) {
            return 0;
        }
    }
}
