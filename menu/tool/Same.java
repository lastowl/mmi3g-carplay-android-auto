import java.io.*;import java.util.*;import java.util.zip.*;
import jdk.internal.org.objectweb.asm.*;import jdk.internal.org.objectweb.asm.util.*;
public class Same{
 static String dump(byte[] b){StringWriter s=new StringWriter();final PrintWriter p=new PrintWriter(s);
  new ClassReader(b).accept(new ClassVisitor(Opcodes.ASM5,new TraceClassVisitor(null,new Textifier(),p)){public void visitInnerClass(String a,String c,String d,int e){} public void visitOuterClass(String a,String c,String d){}},0);p.flush();return s.toString();}
 static byte[] get(ZipFile z,String n)throws Exception{ZipEntry e=z.getEntry(n);if(e==null)return null;DataInputStream i=new DataInputStream(z.getInputStream(e));byte[] b=new byte[(int)e.getSize()];i.readFully(b);return b;}
 public static void main(String[] a)throws Exception{ZipFile x=new ZipFile(a[0]),y=new ZipFile(a[1]);int bad=0,n=0;
  for(Enumeration<? extends ZipEntry> e=x.entries();e.hasMoreElements();){String s=e.nextElement().getName();if(!s.endsWith(".class"))continue;n++;byte[] o=get(y,s);if(o==null){System.out.println("missing "+s);bad++;continue;}
   String p=dump(get(x,s)),q=dump(o);if(!p.equals(q)){bad++;String[] u=p.split("\n"),v=q.split("\n");int k=0;while(k<u.length&&k<v.length&&u[k].equals(v[k]))k++;System.out.println("DIFF "+s+" line "+k+"\n  "+(k<u.length?u[k]:"end")+"\n  "+(k<v.length?v[k]:"end"));}
   else System.out.println("same "+s+" lines="+p.split("\n").length);}
  System.out.println("classes="+n+" different="+bad);}}
