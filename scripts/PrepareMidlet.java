import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.jar.*;
import java.util.zip.*;
import org.microemu.android.asm.AndroidProducer;
import org.microemu.android.asm.MethodRenamer;

/** Uses the upstream J2ME Loader Java bytecode compatibility layer.
 *  Game assets are copied without change; no gameplay is reimplemented.
 */
public class PrepareMidlet {
    private static Path safe(Path base, String name) throws IOException {
        Path output = base.resolve(name).normalize();
        if (!output.startsWith(base)) throw new IOException("Unsafe JAR entry: " + name);
        return output;
    }
    public static void main(String[] args) throws Exception {
        Path jar = Paths.get(args[0]).toAbsolutePath();
        Path project = Paths.get(args[1]).toAbsolutePath();
        Path resources = project.resolve("app/src/midlet/resources");
        Path lib = project.resolve("app/libs/ninja-game.jar");
        Files.createDirectories(lib.getParent());
        Files.createDirectories(resources);
        Map<String, byte[]> classes = new LinkedHashMap<>();
        int count = 0;
        try (ZipFile input = new ZipFile(jar.toFile())) {
            for (ZipEntry entry : Collections.list(input.entries())) {
                if (entry.isDirectory()) continue;
                String name = entry.getName();
                byte[] bytes;
                try (InputStream in = input.getInputStream(entry)) { bytes = in.readAllBytes(); }
                if (name.endsWith(".class")) {
                    classes.put(name, bytes);
                } else if (name.equalsIgnoreCase("META-INF/MANIFEST.MF")) {
                    Path out = resources.resolve("MIDLET-META-INF/MANIFEST.MF");
                    Files.createDirectories(out.getParent());
                    Files.write(out, bytes);
                } else if (!name.startsWith("META-INF/")) {
                    Path out = safe(resources, name);
                    Files.createDirectories(out.getParent());
                    Files.write(out, bytes);
                    count++;
                }
            }
        }
        if (!classes.containsKey("Midlet.class")) throw new IOException("Expected MIDlet missing");
        MethodRenamer.Builder builder = new MethodRenamer.Builder();
        for (byte[] c : classes.values()) builder.addClass(c);
        MethodRenamer renamer = builder.build();
        try (JarOutputStream output = new JarOutputStream(Files.newOutputStream(lib))) {
            for (Map.Entry<String, byte[]> e : classes.entrySet()) {
                output.putNextEntry(new JarEntry(e.getKey()));
                output.write(AndroidProducer.instrument(e.getValue(), e.getKey(), renamer));
                output.closeEntry();
            }
        }
        System.out.println("Prepared " + classes.size() + " Java classes and " + count + " unchanged resources.");
    }
}
