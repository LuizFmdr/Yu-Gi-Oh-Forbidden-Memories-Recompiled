package dev.tcg2005.board;

import static org.junit.Assert.*;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InterruptedIOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.security.MessageDigest;
import java.util.HexFormat;
import java.util.zip.ZipEntry;
import java.util.zip.ZipOutputStream;
import org.junit.Rule;
import org.junit.Test;
import org.junit.rules.TemporaryFolder;

public class DuelDataTest {
    @Rule public TemporaryFolder folder = new TemporaryFolder();

    private static byte[] pack(String... extra) throws Exception {
        var out = new ByteArrayOutputStream();
        try (var zip = new ZipOutputStream(out)) {
            for (String name : new String[]{"duel.tsv", "names.json", "scripts/constant.lua",
                    "scripts/utility.lua", "scripts/official/c53582587.lua", "scripts/official/c70095154.lua"}) {
                zip.putNextEntry(new ZipEntry(name));
                zip.write(1);
            }
            for (String name : extra) {
                zip.putNextEntry(new ZipEntry(name));
                zip.write(2);
            }
        }
        return out.toByteArray();
    }

    private static String hash(byte[] bytes) throws Exception {
        return HexFormat.of().formatHex(MessageDigest.getInstance("SHA-256").digest(bytes));
    }

    private Path install(byte[] bytes) throws Exception {
        return DuelData.install(folder.getRoot().toPath(), hash(bytes), new ByteArrayInputStream(bytes));
    }

    @Test public void missingOrTruncatedPackPreservesPriorInstall() throws Exception {
        Path previous = install(pack());
        var update = pack("scripts/another.lua");
        Path parent = folder.getRoot().toPath();
        assertThrows(IOException.class, () -> install(new byte[0]));
        assertThrows(IOException.class, () -> DuelData.install(parent, hash(update),
                new ByteArrayInputStream(update, 0, update.length - 1)));
        assertTrue(Files.isRegularFile(previous.resolve("duel.tsv")));
        assertFalse(Files.exists(parent.resolve("duel-" + hash(update))));
    }

    @Test public void interruptedCopyAndKilledProcessCanRetry() throws Exception {
        Path stage = folder.getRoot().toPath().resolve("duel.partial");
        byte[] data = pack();
        Thread.currentThread().interrupt();
        try {
            assertThrows(InterruptedIOException.class, () -> install(data));
        } finally {
            Thread.interrupted();
        }
        assertFalse(Files.exists(stage));
        Files.createDirectory(stage);
        Files.createFile(stage.resolve("old"));
        Path root = install(data);
        assertFalse(Files.exists(stage));
        assertFalse(Files.exists(root.resolve("old")));
        assertTrue(Files.isRegularFile(root.resolve("names.json")));
        Files.delete(root.resolve("scripts/constant.lua"));
        assertEquals(root, install(data));
        assertTrue(Files.isRegularFile(root.resolve("scripts/constant.lua")));
    }

    @Test public void invalidEntryCannotEscapeTheStagingDirectory() {
        assertThrows(IOException.class, () -> install(pack("../oops")));
        assertFalse(Files.exists(folder.getRoot().toPath().resolve("oops")));
    }
}
