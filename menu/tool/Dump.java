import java.io.*; import java.util.*; import java.util.zip.*;
import jdk.internal.org.objectweb.asm.*; import jdk.internal.org.objectweb.asm.tree.*;
public class Dump { 
  static Integer val(AbstractInsnNode x){int o=x.getOpcode(); if(o>=2&&o<=8)return o-3; if(x instanceof IntInsnNode&&o!=Opcodes.NEWARRAY)return ((IntInsnNode)x).operand; if(x instanceof LdcInsnNode&&((LdcInsnNode)x).cst instanceof Integer)return (Integer)((LdcInsnNode)x).cst; return null;}
  public static void main(String[] a) throws Exception { ZipFile z=new ZipFile(a[0]); InputStream i=z.getInputStream(z.getEntry("de/audi/tghu/media/hmi/d4/MediaScreenBag2.class")); ByteArrayOutputStream o=new ByteArrayOutputStream(); byte[] b=new byte[8192]; int k; while((k=i.read(b))>0)o.write(b,0,k);
    ClassNode n=new ClassNode(); new ClassReader(o.toByteArray()).accept(n,0);
    for(Object mo:n.methods){ MethodNode m=(MethodNode)mo; int idx=0; List<String> log=new ArrayList<String>(); List<Integer> v=new ArrayList<Integer>(); int hit=-1;
      for(AbstractInsnNode x=m.instructions.getFirst();x!=null;x=x.getNext()){ idx++; Integer q=val(x); if(q!=null)v.add(q);
        if(x.getOpcode()==Opcodes.NEWARRAY||x.getOpcode()==Opcodes.ANEWARRAY)v.add(-777);
        if(x instanceof MethodInsnNode||x.getOpcode()==Opcodes.PUTFIELD){ String s=x instanceof MethodInsnNode?((MethodInsnNode)x).name:((FieldInsnNode)x).name; log.add(idx+" "+s+" "+v); 
          if(s.equals("setModelID")&&v.contains(21413)) {System.out.println("### "+m.name+m.desc); for(int j=Math.max(0,log.size()-9);j<log.size();j++)System.out.println(log.get(j)); hit=14;} else if(hit-->0) System.out.println("   "+log.get(log.size()-1)); v.clear(); } } } } }
