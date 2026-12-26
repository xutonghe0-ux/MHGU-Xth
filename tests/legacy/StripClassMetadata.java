import java.nio.file.*;
import java.util.jar.*;
import java.util.zip.*;
import java.io.*;
import jdk.internal.org.objectweb.asm.*;
public class StripClassMetadata {
 public static void main(String[] args) throws Exception {
  try (JarFile input=new JarFile(args[0]); JarOutputStream output=new JarOutputStream(new FileOutputStream(args[1]))) {
   var entries=input.entries();
   while(entries.hasMoreElements()) {
    var entry=entries.nextElement(); byte[] data=input.getInputStream(entry).readAllBytes();
    if(entry.getName().endsWith(".class")) {
     ClassReader reader=new ClassReader(data); ClassWriter writer=new ClassWriter(0);
     ClassVisitor visitor=new ClassVisitor(Opcodes.ASM8,writer) {
      @Override public MethodVisitor visitMethod(int access,String name,String descriptor,String signature,String[] exceptions) {
       return new MethodVisitor(Opcodes.ASM8,super.visitMethod(access,name,descriptor,signature,exceptions)) {
        @Override public void visitParameter(String name,int access) { if(name!=null) super.visitParameter(name,access); }
       };
      }
     };
     reader.accept(visitor,ClassReader.SKIP_DEBUG); data=writer.toByteArray();
    }
    output.putNextEntry(new JarEntry(entry.getName()));output.write(data);output.closeEntry();
   }
  }
 }
}
