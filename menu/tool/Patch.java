import java.io.*; import java.util.zip.*;
import jdk.internal.org.objectweb.asm.*;
import jdk.internal.org.objectweb.asm.tree.*;
public class Patch {
  static final String P="de/audi/tghu/media/app/", L="de/audi/atip/hmi/modelaccess/ListModelApp";
  static int hits;
  public static void main(String[] a) throws Exception {
    ZipFile z=new ZipFile(a[0]);
    for (final String n : new String[]{"SourceController","r"}) {
      InputStream i=z.getInputStream(z.getEntry(P+n+".class")); ByteArrayOutputStream o=new ByteArrayOutputStream(); byte[] b=new byte[8192]; int k; while((k=i.read(b))>0)o.write(b,0,k);
      ClassReader r=new ClassReader(o.toByteArray()); ClassWriter w=new ClassWriter(r,0); hits=0;
      r.accept(new ClassVisitor(Opcodes.ASM5,w){
        public MethodVisitor visitMethod(int acc,final String m,final String d,String s,String[] e){
          MethodVisitor v=super.visitMethod(acc,m,d,s,e);
          if(n.equals("r")&&m.equals("itemSelected")) return new MethodVisitor(Opcodes.ASM5,v){
            public void visitCode(){super.visitCode();hits++;Label go=new Label();
              visitVarInsn(Opcodes.ILOAD,1);visitVarInsn(Opcodes.ILOAD,2);
              visitMethodInsn(Opcodes.INVOKESTATIC,"smartphone/Entry","selected","(II)Z",false);
              visitJumpInsn(Opcodes.IFEQ,go);visitInsn(Opcodes.RETURN);visitLabel(go);}};
          if(n.equals("r")&&m.equals("keyTyped")&&d.equals("(III)V")) return new MethodVisitor(Opcodes.ASM5,v){
            public void visitCode(){super.visitCode();hits++;visitVarInsn(Opcodes.ILOAD,1);
              visitMethodInsn(Opcodes.INVOKESTATIC,"smartphone/Entry","typed","(I)V",false);}};
          if(n.equals("SourceController")&&m.equals("activateSource")&&d.equals("(I)Z")) return new MethodVisitor(Opcodes.ASM5,v){
            public void visitCode(){super.visitCode();hits++;visitVarInsn(Opcodes.ILOAD,1);
              visitMethodInsn(Opcodes.INVOKESTATIC,"smartphone/Entry","activated","(I)V",false);}};
          if(n.equals("SourceController")&&m.equals("reactivateActiveSource")&&d.equals("()V")) return new MethodVisitor(Opcodes.ASM5,v){
            public void visitCode(){super.visitCode();hits++;visitMethodInsn(Opcodes.INVOKESTATIC,"smartphone/Entry","again","()V",false);}};
          if(n.equals("SourceController")&&m.equals("a")&&d.equals("(I)V")) return new MethodVisitor(Opcodes.ASM5,v){
            public void visitMethodInsn(int op,String ow,String nm,String ds,boolean itf){
              if(op==Opcodes.INVOKESPECIAL&&ow.equals(P+n)&&nm.equals("g")&&ds.equals("()V")){hits++;
                super.visitMethodInsn(Opcodes.INVOKESTATIC,"smartphone/Entry","add","(Ljava/lang/Object;)V",false);
                super.visitVarInsn(Opcodes.ALOAD,0);}
              super.visitMethodInsn(op,ow,nm,ds,itf);}};
          return v;}},0);
      if(hits!=(n.equals("r")?2:3)) throw new Error(n+" hits "+hits);
      File f=new File(a[1],P+n+".class"); f.getParentFile().mkdirs(); FileOutputStream x=new FileOutputStream(f); x.write(w.toByteArray()); x.close(); System.out.println("patched "+n);
    }   speech(z,a[1]); radio(z,a[1]); band(z,a[1]); icon(z,a[1]); online(z,a[1]); wifi(z,a[1]); if(System.getProperty("order")!=null) animation(z,a[1]); }
  /* our icon as a fifth group of four (blank, normal, dimmed, chosen) for every widget that shows list 21413 */
  /* Test only, not in the add-on. Idea: Animation.o() starts its frame timer
   * before marking the animation active, so a frame could be lost. DISPROVED as
   * the cause of the freeze (soak raceA: a 300 ms gap there, 6 of 6 opened).
   * -Dorder=audi|fixed, -Dpause=MS */
  static void animation(ZipFile z,String out) throws Exception {
    String c="de/audi/tghu/hmi/view/Animation"; InputStream i=z.getInputStream(z.getEntry(c+".class")); ByteArrayOutputStream o=new ByteArrayOutputStream(); byte[] b=new byte[8192]; int k; while((k=i.read(b))>0)o.write(b,0,k);
    ClassReader r=new ClassReader(o.toByteArray()); ClassNode n=new ClassNode(); r.accept(n,0); int done=0;
    boolean audi="audi".equals(System.getProperty("order")); long pause=Long.getLong("pause",0).longValue();
    for(Object mo:n.methods){ MethodNode m=(MethodNode)mo; if(!m.name.equals("o")||!m.desc.equals("()V")) continue;
      MethodInsnNode timer=null,active=null;
      for(AbstractInsnNode x=m.instructions.getFirst();x!=null;x=x.getNext()) if(x instanceof MethodInsnNode){ MethodInsnNode y=(MethodInsnNode)x;
        if(y.owner.equals(c)&&y.name.equals("f")&&y.desc.equals("()V")){ if(timer!=null) throw new Error("two timers"); timer=y; }
        if(y.owner.equals(c)&&y.name.equals("activateAnimation")&&y.desc.equals("()V")){ if(active!=null) throw new Error("two activations"); active=y; } }
      if(timer==null||active==null||m.instructions.indexOf(timer)>m.instructions.indexOf(active)) throw new Error("unexpected animation code");
      AbstractInsnNode self=timer.getPrevious(); if(self.getOpcode()!=Opcodes.ALOAD) throw new Error("unexpected call");
      if(!audi){ m.instructions.remove(self); m.instructions.remove(timer); InsnList l=new InsnList(); l.add(self); l.add(timer); m.instructions.insert(active,l); }
      if(pause>0){ InsnList l=new InsnList(); l.add(new LdcInsnNode(Long.valueOf(pause))); l.add(new MethodInsnNode(Opcodes.INVOKESTATIC,"java/lang/Thread","sleep","(J)V",false)); m.instructions.insert(timer,l); }
      done++; }
    if(done!=1) throw new Error("animation "+done);
    ClassWriter w=new ClassWriter(r,0); n.accept(w);
    File f=new File(out,c+".class"); f.getParentFile().mkdirs(); FileOutputStream x=new FileOutputStream(f); x.write(w.toByteArray()); x.close(); System.out.println("patched animation order="+(audi?"audi":"fixed")+" pause="+pause);
  }
  static void band(ZipFile z,String out) throws Exception {
    String c="de/audi/tghu/tuner/app/TunerActionProxyImpl"; InputStream i=z.getInputStream(z.getEntry(c+".class")); ByteArrayOutputStream o=new ByteArrayOutputStream(); byte[] b=new byte[8192]; int k; while((k=i.read(b))>0)o.write(b,0,k);
    ClassReader r=new ClassReader(o.toByteArray()); ClassWriter w=new ClassWriter(r,0); hits=0;
    r.accept(new ClassVisitor(Opcodes.ASM5,w){
      public MethodVisitor visitMethod(int acc,String m,String d,String s,String[] e){
        MethodVisitor v=super.visitMethod(acc,m,d,s,e); final int step=m.equals("tunTmpBandChangeEntered")?0:m.equals("tunTmpBandChangeLeft")?1:-1;
        if(step<0||!d.equals("(I)V")) return v;
        return new MethodVisitor(Opcodes.ASM5,v){
          public void visitCode(){super.visitCode();hits++;Label go=new Label();visitInsn(Opcodes.ICONST_0+step);
            visitMethodInsn(Opcodes.INVOKESTATIC,"smartphone/Entry","band","(I)Z",false);visitJumpInsn(Opcodes.IFEQ,go);visitInsn(Opcodes.RETURN);visitLabel(go);}};}},0);
    if(hits!=2) throw new Error("band hits "+hits);
    File f=new File(out,c+".class"); f.getParentFile().mkdirs(); FileOutputStream x=new FileOutputStream(f); x.write(w.toByteArray()); x.close(); System.out.println("patched TunerActionProxyImpl");
  }
  static void radio(ZipFile z,String out) throws Exception {
    String c="de/audi/tghu/tuner/app/TunerStatus"; InputStream i=z.getInputStream(z.getEntry(c+".class")); ByteArrayOutputStream o=new ByteArrayOutputStream(); byte[] b=new byte[8192]; int k; while((k=i.read(b))>0)o.write(b,0,k);
    ClassReader r=new ClassReader(o.toByteArray()); ClassWriter w=new ClassWriter(r,0); hits=0;
    r.accept(new ClassVisitor(Opcodes.ASM5,w){
      public MethodVisitor visitMethod(int acc,String m,String d,String s,String[] e){
        MethodVisitor v=super.visitMethod(acc,m,d,s,e);
        if(!m.equals("setAudioFocus")||!d.equals("(ZI)V")) return v;
        return new MethodVisitor(Opcodes.ASM5,v){
          public void visitCode(){super.visitCode();hits++;visitVarInsn(Opcodes.ILOAD,0);
            visitMethodInsn(Opcodes.INVOKESTATIC,"smartphone/Entry","radio","(Z)V",false);}};}},0);
    if(hits!=1) throw new Error("radio hits "+hits);
    File f=new File(out,c+".class"); f.getParentFile().mkdirs(); FileOutputStream x=new FileOutputStream(f); x.write(w.toByteArray()); x.close(); System.out.println("patched TunerStatus");
  }
  /* the online state: "connected" while the phone gives internet; and what the modem says is remembered */
  static void online(ZipFile z,String out) throws Exception {
    final String S="Lorg/dsi/ifc/dataconnection/DataConnectionStateStruct;",U="de/audi/tghu/settings/app/umts/UmtsDefaultListener";
    for(final String c : new String[]{"de/audi/atip/sysapp/DataConnectionUtils",U}) {
      InputStream i=z.getInputStream(z.getEntry(c+".class")); ByteArrayOutputStream o=new ByteArrayOutputStream(); byte[] b=new byte[8192]; int k; while((k=i.read(b))>0)o.write(b,0,k);
      ClassReader r=new ClassReader(o.toByteArray()); ClassWriter w=new ClassWriter(r,0); hits=0;
      r.accept(new ClassVisitor(Opcodes.ASM5,w){
        public MethodVisitor visitMethod(int acc,String m,String d,String s,String[] e){
          MethodVisitor v=super.visitMethod(acc,m,d,s,e);
          if(m.equals("isLocalNetMode")&&d.equals("()Z")) return new MethodVisitor(Opcodes.ASM5,v){
            public void visitCode(){super.visitCode();hits++;Label go=new Label();visitFieldInsn(Opcodes.GETSTATIC,"smartphone/Online","on","Z");
              visitJumpInsn(Opcodes.IFEQ,go);visitInsn(Opcodes.ICONST_1);visitInsn(Opcodes.IRETURN);visitLabel(go);}};
          if(m.equals("updateStateDataConnection")&&d.equals("("+S+"I)V")) return new MethodVisitor(Opcodes.ASM5,v){
            public void visitCode(){super.visitCode();hits++;visitVarInsn(Opcodes.ALOAD,0);visitVarInsn(Opcodes.ALOAD,1);visitVarInsn(Opcodes.ILOAD,2);
              visitMethodInsn(Opcodes.INVOKESTATIC,"smartphone/Online","heard","(L"+U+";"+S+"I)V",false);}
            public void visitMaxs(int st,int lo){super.visitMaxs(Math.max(st,3),lo);}};
          return v;}},0);
      if(hits!=1) throw new Error("online "+c+" hits "+hits);
      File f=new File(out,c+".class"); f.getParentFile().mkdirs(); FileOutputStream x=new FileOutputStream(f); x.write(w.toByteArray()); x.close(); System.out.println("patched "+c);
    }
  }
  /* the car's own Wi-Fi: what Audi's network service tells Audi's menus, we hear too */
  static void wifi(ZipFile z,String out) throws Exception {
    String c="de/audi/tghu/settings/app/wlan/WlanListener"; InputStream i=z.getInputStream(z.getEntry(c+".class")); ByteArrayOutputStream o=new ByteArrayOutputStream(); byte[] b=new byte[8192]; int k; while((k=i.read(b))>0)o.write(b,0,k);
    ClassReader r=new ClassReader(o.toByteArray()); ClassWriter w=new ClassWriter(r,0); hits=0; final String A="[Lorg/dsi/ifc/wlan/Profile;";
    r.accept(new ClassVisitor(Opcodes.ASM5,w){
      public MethodVisitor visitMethod(int acc,String m,String d,String s,String[] e){
        MethodVisitor v=super.visitMethod(acc,m,d,s,e); final boolean p=m.equals("updateProfiles")&&d.equals("("+A+"I)V"),q=m.equals("updateRFActive")&&d.equals("(II)V");
        if(!p&&!q) return v;
        return new MethodVisitor(Opcodes.ASM5,v){
          public void visitCode(){super.visitCode();hits++;visitVarInsn(p?Opcodes.ALOAD:Opcodes.ILOAD,1);visitVarInsn(Opcodes.ILOAD,2);
            visitMethodInsn(Opcodes.INVOKESTATIC,"smartphone/Wifi",p?"profiles":"radio",p?"("+A+"I)V":"(II)V",false);}
          public void visitMaxs(int st,int lo){super.visitMaxs(Math.max(st,2),lo);}};}},0);
    if(hits!=2) throw new Error("wifi hits "+hits);
    File f=new File(out,c+".class"); f.getParentFile().mkdirs(); FileOutputStream x=new FileOutputStream(f); x.write(w.toByteArray()); x.close(); System.out.println("patched WlanListener");
  }
  /* the speech button: ours first, while CarPlay is in front */
  static void speech(ZipFile z,String out) throws Exception {
    String c="de/audi/tghu/sdsmanager/app/SDSHMIListener"; InputStream i=z.getInputStream(z.getEntry(c+".class")); ByteArrayOutputStream o=new ByteArrayOutputStream(); byte[] b=new byte[8192]; int k; while((k=i.read(b))>0)o.write(b,0,k);
    ClassReader r=new ClassReader(o.toByteArray()); ClassWriter w=new ClassWriter(r,0); hits=0;
    r.accept(new ClassVisitor(Opcodes.ASM5,w){
      public MethodVisitor visitMethod(int acc,String m,String d,String s,String[] e){
        MethodVisitor v=super.visitMethod(acc,m,d,s,e); final int step=m.equals("keyPressed")?0:m.equals("keyTyped")?1:m.equals("keyReleased")?2:-1;
        if(step<0||!d.equals("(III)V")) return v;
        return new MethodVisitor(Opcodes.ASM5,v){
          public void visitCode(){super.visitCode();hits++;Label go=new Label();visitVarInsn(Opcodes.ILOAD,1);visitInsn(Opcodes.ICONST_0+step);
            visitMethodInsn(Opcodes.INVOKESTATIC,"smartphone/Entry","speech","(II)Z",false);
            visitJumpInsn(Opcodes.IFEQ,go);visitInsn(Opcodes.RETURN);visitLabel(go);}
          public void visitMaxs(int st,int lo){super.visitMaxs(Math.max(st,2),lo);}};}},0);
    if(hits!=3) throw new Error("speech hits "+hits);
    File f=new File(out,c+".class"); f.getParentFile().mkdirs(); FileOutputStream x=new FileOutputStream(f); x.write(w.toByteArray()); x.close(); System.out.println("patched SDSHMIListener");
  }
  static void icon(ZipFile z,String out) throws Exception {
    String c="de/audi/tghu/media/hmi/d4/MediaScreenBag2"; InputStream i=z.getInputStream(z.getEntry(c+".class")); ByteArrayOutputStream o=new ByteArrayOutputStream(); byte[] b=new byte[8192]; int k; while((k=i.read(b))>0)o.write(b,0,k);
    ClassReader r=new ClassReader(o.toByteArray()); ClassNode n=new ClassNode(); r.accept(n,0); int h=0;
    for(Object mo:n.methods){ AbstractInsnNode last=null;
      for(AbstractInsnNode x=((MethodNode)mo).instructions.getFirst();x!=null;x=x.getNext()){
        if(!(x instanceof MethodInsnNode)) continue; String m=((MethodInsnNode)x).name;
        if(m.equals("setBitmaps")) last=x;
        if(m.equals("setModelID")&&last!=null&&x.getPrevious() instanceof IntInsnNode&&((IntInsnNode)x.getPrevious()).operand==21413)
          for(AbstractInsnNode y=last;y!=null;y=y.getPrevious())
            if(y.getOpcode()==Opcodes.NEWARRAY){
              IntInsnNode size=(IntInsnNode)y.getPrevious(); if(size.operand!=16) throw new Error("icon list size "+size.operand);
              size.operand=20; InsnList add=new InsnList(); int[] v={8115,28981,28981,28981};
              for(int q=0;q<4;q++){ add.add(new InsnNode(Opcodes.DUP)); add.add(new IntInsnNode(Opcodes.BIPUSH,16+q)); add.add(new IntInsnNode(Opcodes.SIPUSH,v[q])); add.add(new InsnNode(Opcodes.IASTORE)); }
              ((MethodNode)mo).instructions.insertBefore(last,add); h++; break; }
      } }
    if(h<1) throw new Error("no icon list"); ClassWriter w=new ClassWriter(r,0); n.accept(w);
    File f=new File(out,c+".class"); f.getParentFile().mkdirs(); FileOutputStream x=new FileOutputStream(f); x.write(w.toByteArray()); x.close(); System.out.println("patched icon lists "+h);
} }
