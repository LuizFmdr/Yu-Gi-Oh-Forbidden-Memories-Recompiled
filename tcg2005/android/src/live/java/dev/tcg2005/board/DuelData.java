package dev.tcg2005.board;

import android.content.Context;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InterruptedIOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.Comparator;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

import static java.nio.file.StandardCopyOption.ATOMIC_MOVE;

/** The only source is the build's pinned pack. This never opens a player file. */
final class DuelData {
    static Path prepare(Context context) throws IOException {
        try (InputStream hash = context.getAssets().open("duel.sha256");
             InputStream pack = context.getAssets().open("duel.zip")) {
            return install(context.getNoBackupFilesDir().toPath(),
                    new String(bytes(hash), StandardCharsets.US_ASCII), pack);
        }
    }

    private static byte[] bytes(InputStream input) throws IOException {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buffer = new byte[16384];
        int count;
        while ((count = input.read(buffer)) != -1) out.write(buffer, 0, count);
        return out.toByteArray();
    }

    private static void remove(Path path) throws IOException {
        if (!Files.exists(path)) return;
        try (var walk = Files.walk(path)) {
            for (Path file : walk.sorted(Comparator.reverseOrder()).toArray(Path[]::new)) {
                Files.delete(file);
            }
        }
    }

    private static boolean ready(Path path) {
        return Files.isRegularFile(path.resolve("duel.tsv"))
                && Files.isRegularFile(path.resolve("names.json"))
                && Files.isRegularFile(path.resolve("scripts/constant.lua"))
                && Files.isRegularFile(path.resolve("scripts/utility.lua"))
                && Files.isRegularFile(path.resolve("scripts/official/c53582587.lua"))
                && Files.isRegularFile(path.resolve("scripts/official/c70095154.lua"));
    }

    static synchronized Path install(Path parent, String expected, InputStream input) throws IOException {
        if (!expected.matches("[a-f0-9]{64}")) throw new IOException("Missing duel pack ID");
        Path target = parent.resolve("duel-" + expected);
        if (ready(target)) return target;

        byte[] pack = bytes(input);
        try {
            byte[] hash = MessageDigest.getInstance("SHA-256").digest(pack);
            StringBuilder actual = new StringBuilder();
            for (byte b : hash) actual.append(String.format("%02x", b));
            if (!expected.contentEquals(actual)) throw new IOException("Incomplete duel pack");
        } catch (NoSuchAlgorithmException impossible) {
            throw new AssertionError(impossible);
        }

        Path stage = parent.resolve("duel.partial");
        remove(stage); // A killed process may have left a partial extraction.
        Files.createDirectory(stage);
        try (ZipInputStream zip = new ZipInputStream(new ByteArrayInputStream(pack))) {
            ZipEntry entry;
            while ((entry = zip.getNextEntry()) != null) {
                if (Thread.currentThread().isInterrupted()) throw new InterruptedIOException();
                Path dest = stage.resolve(entry.getName()).normalize();
                if (!dest.startsWith(stage) || entry.isDirectory()) throw new IOException("Invalid pack path");
                Files.createDirectories(dest.getParent());
                Files.copy(zip, dest);
            }
            if (!ready(stage)) throw new IOException("Missing starter data");
            remove(target);
            return Files.move(stage, target, ATOMIC_MOVE);
        } finally {
            remove(stage);
        }
    }
}
