package com.mhgu.xth;
import java.nio.file.*;
import java.io.*;
import java.util.*;
import java.util.zip.*;
class Scan591 {
 public static void main(String[] args)throws Exception{
    Path root=Files.createTempDirectory(Path.of("build"),"scan591");
    Path d=Files.createDirectories(root.resolve("Download"));
    Path out=Files.createDirectories(root.resolve("mods"));
    Files.createDirectories(d.resolve("romfs"));
    Files.writeString(d.resolve("example.txt"),"\ufeff[One]\n04000000 00000000 00000000\n");
    Files.writeString(d.resolve("other.txt"),"[Notes]\nplain text");
    Files.writeString(out.resolve("old.ips"),"");
    Files.writeString(d.resolve("patch.ips"),"");
    Files.writeString(d.resolve("bad.zip"),"");
    try(ZipOutputStream z=new ZipOutputStream(Files.newOutputStream(d.resolve("m.zip")))){
      for(String s:List.of("v1/romfs/a","v2/exefs/b")){z.putNextEntry(new ZipEntry(s));z.write(1);z.closeEntry();}
    }
    for(boolean mod:new boolean[]{false,true}){
      DiskScan scan=new DiskScan();
      scan.run(List.of(root.toFile()),List.of(out.toFile()),mod,p->{});
      assert scan.items.size()==(mod?4:1):scan.items.size();
      assert DiskScan.selected(scan.items).isEmpty();
      scan.items.get(0).selected=true;
      assert DiskScan.selected(scan.items).size()==1;
      scan.items.get(0).selected=false;
      assert DiskScan.selected(scan.items).isEmpty();
      if(mod){
        for(DiskScan.Item i:scan.items)if(i.variant.equals("v2"))i.selected=true;
        for(DiskScan.Item i:DiskScan.selected(scan.items))ModFiles.install(i.file,i.variant,out.toFile(),(a,b)->a.transferTo(b));
        assert Files.exists(out.resolve("v2/exefs/b")) && !Files.exists(out.resolve("v1"));
      }
    }
    assert DiskScan.uniqueCheat(d.toFile(),"example.txt").equals("example (2).txt");
    DiskScan stop=new DiskScan();
    stop.run(List.of(root.toFile()),List.of(),true,p->stop.stopped=true);
    assert stop.items.isEmpty();
    Path sub=Files.createDirectories(root.resolve("chosen/sub"));
    Files.copy(d.resolve("example.txt"),sub.resolve("more.txt"));
    DiskScan one=new DiskScan();
    one.run(List.of(sub.getParent().toFile()),List.of(),false,true,p->{});
    assert one.items.size()==1 && !one.items.get(0).selected;
    assert one.items.get(0).file.getName().equals("more.txt");
    Files.createDirectories(sub.resolve("romfs"));
    DiskScan mod=new DiskScan();
    mod.run(List.of(sub.toFile()),List.of(),true,true,p->{});
    assert mod.items.size()==1 && mod.items.get(0).file.equals(sub.toFile().getCanonicalFile());
    System.out.println("PASS scan591 + folder592");
 }
}
