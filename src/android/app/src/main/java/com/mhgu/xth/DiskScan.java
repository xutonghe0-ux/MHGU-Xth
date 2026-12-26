package com.mhgu.xth;

import java.io.*;
import java.util.*;
import java.nio.file.Files;
import java.nio.charset.StandardCharsets;
import java.util.regex.Pattern;

final class DiskScan {
    static final class Item {
        final File file;
        final String variant;
        boolean selected;
        Item(File f,String v){ file=f; variant=v; }
        String label(){ return file.getPath()+(variant.isEmpty()?"":"  ›  "+variant); }
    }
    private static final Pattern CODE=Pattern.compile("(?i)[0-9a-f]{8}(?:\\s+[0-9a-f]{8})*");
    static boolean cheat(File f) throws IOException {
        if(!f.getName().toLowerCase(Locale.ROOT).endsWith(".txt") || f.getName().equalsIgnoreCase("_off.txt")) return false;
        char[] buf=new char[65536];
        int n=0;
        try(Reader in=new InputStreamReader(new FileInputStream(f),StandardCharsets.UTF_8)){
            while(n<buf.length){
                int count=in.read(buf,n,buf.length-n);
                if(count<=0) break;
                n+=count;
            }
        }
        boolean header=false;
        for(String line:new String(buf,0,n).replace("\ufeff","").split("\n")){
            String s=line.trim();
            if(s.length()>2 && ((s.startsWith("[") && s.endsWith("]")) || (s.startsWith("{") && s.endsWith("}")))) header=true;
            else if(header && s.length()<256 && CODE.matcher(s).matches()) return true;
        }
        return false;
    }
    static List<Item> selected(List<Item> items){
        List<Item> chosen=new ArrayList<>();
        for(Item item:items)if(item.selected)chosen.add(item);
        return chosen;
    }
    static String uniqueCheat(File dir,String name){
        if(!new File(dir,name).exists())return name;
        String base=name.substring(0,name.length()-4);
        int k=2;
        do{name=base+" ("+(k++)+").txt";}while(new File(dir,name).exists());
        return name;
    }
    volatile boolean stopped;
    int skipped;
    final List<Item> items=new ArrayList<>();
    void run(List<File> volumes,List<File> exclude,boolean mods,java.util.function.Consumer<String> progress) throws IOException {
        run(volumes,exclude,mods,false,progress);
    }
    void run(List<File> volumes,List<File> exclude,boolean mods,boolean folder,java.util.function.Consumer<String> progress) throws IOException {
        Set<File> skip=new HashSet<>();
        for(File f:exclude)skip.add(f.getCanonicalFile());
        Deque<File> dirs=new ArrayDeque<>();
        for(File root:volumes){
            File d=root.getCanonicalFile();
            boolean excluded=false;
            for(File parent=d;parent!=null;parent=parent.getParentFile())if(skip.contains(parent)){excluded=true;break;}
            if(excluded)continue;
            if(folder && mods && ModFiles.part(d.getName())){items.add(new Item(d,""));continue;}
            if(!dirs.contains(d))dirs.add(d);
            skip.add(new File(d,"Android/data"));
            skip.add(new File(d,"Android/obb"));
        }
        long next=0;
        while(!dirs.isEmpty() && !stopped){
            File d=dirs.removeFirst();
            if(skip.contains(d))continue;
            if(System.currentTimeMillis()>=next){
                progress.accept(items.size()+" · "+d);
                next=System.currentTimeMillis()+350;
            }
            File[] files=d.listFiles();
            if(files==null){skipped++;continue;}
            boolean payload=false;
            if(mods) for(File f:files)if(ModFiles.part(f.getName()) && f.isDirectory() && !Files.isSymbolicLink(f.toPath())){payload=true;break;}
            boolean shared=(!folder && volumes.contains(d)) || d.getName().equalsIgnoreCase("Download")
                    || d.getName().equalsIgnoreCase("Downloads") || d.getName().equalsIgnoreCase("Documents");
            if(payload && !shared && d.getParentFile()!=null){
                items.add(new Item(d,""));continue;
            }
            for(File f:files){
                if(stopped)return;
                String name=f.getName();
                if(name.startsWith(".") || Files.isSymbolicLink(f.toPath()))continue;
                if(f.isDirectory()){
                    if(mods && ModFiles.part(name))items.add(new Item(f,""));
                    else dirs.add(f);
                    continue;
                }
                if(!f.isFile())continue;
                try{
                    if(mods && ModFiles.accepts(name)){
                        for(String v:ModFiles.roots(f))items.add(new Item(f,v));
                    }else if(!mods && cheat(f))items.add(new Item(f,""));
                }catch(Exception e){skipped++;}
            }
        }
        items.sort(Comparator.comparing(Item::label,String.CASE_INSENSITIVE_ORDER));
    }
}
