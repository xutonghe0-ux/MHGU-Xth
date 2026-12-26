package com.mhgu.xth;
import java.io.*;
import java.nio.file.*;
import java.util.*;
public class Storage599Test {
 public static void main(String[] args)throws Exception{
  File root=Files.createTempDirectory(Paths.get("build/tmp"),"storage").toFile();
  ModFiles.ensureStorage(root);
  List<File> skip=new ArrayList<>();
  for(String name:new String[]{"mods_off_1","mods_off_2"}){
   File dir=new File(root,name);
   assert dir.isDirectory();
   skip.add(dir);
   File mod=new File(dir,"sample");
   assert new File(mod,"romfs/nativeNX/plugins").mkdirs();
   ModFiles.ensureStorage(root);
   DiskScan scan=new DiskScan();
   scan.run(Arrays.asList(mod),skip,true,true,x->{});
   assert scan.items.isEmpty();
  }
  assert !new File(root,"mods").exists();
  assert new File(root,"visible/romfs").mkdirs();
  DiskScan scan=new DiskScan();
  scan.run(Arrays.asList(root),skip,true,true,x->{});
  assert scan.items.size()==1 && scan.items.get(0).file.getName().equals("visible");
  System.out.println("Storage599 OK");
 }
}
