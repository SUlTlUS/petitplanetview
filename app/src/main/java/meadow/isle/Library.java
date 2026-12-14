package meadow.isle;

import android.content.*;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;
import java.io.*;
import java.util.*;
import java.security.*;

final class Library {
    static final class Item {
        final String name,file;
        Item(String name,String file){this.name=name;this.file=file;}
        boolean local(){return file.startsWith("/");}
        boolean packed(){return Pack.storage(file).endsWith(".mpk");}
    }
    final List<Item> list=new ArrayList<>();
    final SharedPreferences prefs;
    private final File dir;
    Library(Context context){
        dir=context.getFilesDir();
        prefs=context.getSharedPreferences("meadow",Context.MODE_PRIVATE);
        reload();
    }
    void reload(){
        list.clear();
        String order=prefs.getString("order","");
        for(String entry:order.split(",")){
            File f=new File(dir,Pack.storage(entry));
            if(!entry.isEmpty()&&f.isFile())list.add(new Item(prefs.getString(entry,"友邻"),new File(dir,entry).getPath()));
        }
        list.add(new Item("云果","yunguo.mpk"));
        list.add(new Item("娜洛+手套","naluo.mpk"));
        list.add(new Item("娜洛","naluo.mpk#1"));
        list.add(new Item("绵朵莉","mianduoli.mpk"));
        list.add(new Item("艾莎莎尼","aishashani.mpk"));
    }
    int index(String file){
        for(int i=0;i<list.size();i++)if(list.get(i).file.equals(file))return i;
        return 0;
    }
    Item selected(){
        return list.get(index(prefs.getString("selected","yunguo.mpk")));
    }
    String wallpaper(){
        return list.get(index(prefs.getString("wallpaper",selected().file))).file;
    }
    void add(Item item){
        String key=new File(item.file).getName();
        String order=prefs.getString("order","");
        if(!Arrays.asList(order.split(",")).contains(key))order+=key+",";
        prefs.edit().putString(key,item.name).putString("order",order).apply();
        reload();
    }
    void remove(Item item){
        if(!item.local())return;
        File f=new File(Pack.storage(item.file));
        String key=new File(item.file).getName();
        SharedPreferences.Editor edit=prefs.edit().remove(key)
            .putString("order",prefs.getString("order","").replace(key+",",""));
        if(item.file.equals(wallpaper()))edit.putString("wallpaper","yunguo.mpk");
        if(item.file.equals(selected().file))edit.putString("selected","yunguo.mpk");
        edit.apply();reload();
        for(Item other:list)if(f.getPath().equals(Pack.storage(other.file)))return;
        f.delete();
    }
    // Only a private copy is read by WallpaperService. No broad storage or network access.
    List<Item> ingest(ContentResolver resolver,Uri uri) throws Exception {
        if(!"content".equals(uri.getScheme()))throw new IOException("content");
        String name="自选友邻";
        try(Cursor c=resolver.query(uri,new String[]{OpenableColumns.DISPLAY_NAME},null,null,null)){
            if(c!=null && c.moveToFirst() && c.getString(0)!=null)name=c.getString(0).replaceFirst("(?i)\\.glb$","");
        }
        File raw=File.createTempFile("meadow",".tmp",dir);
        File packed=null;
        try{
            MessageDigest sha=MessageDigest.getInstance("SHA-256");
            try(InputStream in=resolver.openInputStream(uri);FileOutputStream out=new FileOutputStream(raw)){
                if(in==null)throw new IOException("open");
                byte[] buf=new byte[32768];int n,count=0;
                while((n=in.read(buf))!=-1){
                    count+=n;
                    if(count>64*1024*1024)throw new IOException("size");
                    out.write(buf,0,n);sha.update(buf,0,n);
                }
            }
            StringBuilder id=new StringBuilder();
            for(byte b:sha.digest())id.append(String.format(Locale.ROOT,"%02x",b&255));
            int magic;
            try(DataInputStream in=new DataInputStream(new FileInputStream(raw))){magic=in.readInt();}
            String[] names={name};
            if(magic==0x504b0304){
                packed=File.createTempFile("pmx",".tmp",dir);
                names=Pack.convert(raw,packed);
                id.append(".mpk");
            }else if(magic==0x676c5446)id.append(".glb");
            else throw new IOException("format");
            File to=new File(dir,id.toString());
            // Reimporting an old single-model cache upgrades it atomically.
            if((packed!=null||!to.exists())&&!(packed==null?raw:packed).renameTo(to))throw new IOException("save");
            List<Item> items=new ArrayList<>();
            for(int i=0;i<names.length;i++)items.add(new Item(names[i],Pack.entry(to.getPath(),i)));
            return items;
        }finally{raw.delete();if(packed!=null)packed.delete();}
    }
}
