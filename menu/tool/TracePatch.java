import java.io.*; import java.util.*; import java.util.zip.*;
import jdk.internal.org.objectweb.asm.*;
/** Test only: calls smartphone.Trace at the start of the animation methods. */
public class TracePatch {
  static final String V="de/audi/tghu/hmi/view/", S="de/audi/atip/hmi/event/TimerSyncer"; static int hits;
  public static void main(String[] a) throws Exception { ZipFile z=new ZipFile(a[0]);
    go(z,a[1],V+"Animation",new HashSet(Arrays.asList(new String[]{"fireTimer","f()V","o()V","activateAnimation","deactivateAnimation","stopAnimation","doErrorHandling","doAnimate","g()V","q()V"})),true);
    go(z,a[1],S,new HashSet(Arrays.asList(new String[]{"fireTimer","cancelTimer"})),false); }
  static void go(ZipFile z,String out,final String c,final Set names,final boolean anim) throws Exception {
    InputStream i=z.getInputStream(z.getEntry(c+".class")); ByteArrayOutputStream o=new ByteArrayOutputStream(); byte[] b=new byte[8192]; int k; while((k=i.read(b))>0)o.write(b,0,k);
    ClassReader r=new ClassReader(o.toByteArray()); ClassWriter w=new ClassWriter(r,ClassWriter.COMPUTE_MAXS); hits=0;
    r.accept(new ClassVisitor(Opcodes.ASM5,w){ public MethodVisitor visitMethod(int acc,final String m,String d,String s,String[] e){
      MethodVisitor v=super.visitMethod(acc,m,d,s,e); if((acc&(Opcodes.ACC_ABSTRACT|Opcodes.ACC_STATIC))!=0||!(names.contains(m)||names.contains(m+d))) return v; hits++;
      return new MethodVisitor(Opcodes.ASM5,v){ public void visitCode(){ super.visitCode(); visitLdcInsn((anim?"":"post.")+m); visitVarInsn(Opcodes.ALOAD,0);
        if(anim){ f("type","I"); f("isAnimating","Z"); f("value","F"); f("target","F"); visitMethodInsn(Opcodes.INVOKESTATIC,"smartphone/Trace","anim","(Ljava/lang/String;Ljava/lang/Object;IZFF)V",false); }
        else visitMethodInsn(Opcodes.INVOKESTATIC,"smartphone/Trace","event","(Ljava/lang/String;Ljava/lang/Object;)V",false); }
        void f(String n,String t){ visitVarInsn(Opcodes.ALOAD,0); visitFieldInsn(Opcodes.GETFIELD,c,n,t); } }; } },0);
    File f=new File(out,c+".class"); f.getParentFile().mkdirs(); FileOutputStream x=new FileOutputStream(f); x.write(w.toByteArray()); x.close(); System.out.println("traced "+c+" "+hits); }
}
