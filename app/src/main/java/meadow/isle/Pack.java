package meadow.isle;

import java.io.*;
import java.nio.charset.Charset;
import java.util.*;
import java.util.zip.*;
import static java.nio.charset.StandardCharsets.UTF_8;

/** Private cache. No archive-controlled path ever reaches the filesystem. */
public final class Pack {
    // A # suffix belongs to the library, never to the archive or to a real path.
    static String entry(String key,int variant){return variant==0?key:key+"#"+variant;}
    static String storage(String key){
        int split=key.lastIndexOf('#');return split<0?key:key.substring(0,split);
    }
    static int variant(String key){
        int split=key.lastIndexOf('#');return split<0?0:Integer.parseInt(key.substring(split+1));
    }
    static String[] convert(File zip, File output) throws IOException {
        try (ZipFile z = new ZipFile(zip, Charset.forName("GBK"));
             DataOutputStream out = new DataOutputStream(new BufferedOutputStream(new FileOutputStream(output)))) {
            List<ZipEntry> entries = new ArrayList<>();
            List<ZipEntry> models = new ArrayList<>();
            Enumeration<? extends ZipEntry> e = z.entries();
            if (z.size() > 2048) throw new IOException("Too many entries");
            while (e.hasMoreElements()) {
                ZipEntry a = e.nextElement();
                String path = a.getName().replace('\\','/').toLowerCase(Locale.ROOT);
                if (path.startsWith("__macosx/") || path.contains("/._")) continue;
                if(path.endsWith(".pmx")){
                    if(path.endsWith("手套.pmx"))models.add(0,a);
                    else models.add(a);
                }
                if (path.endsWith(".png") || path.endsWith(".jpg") || path.endsWith(".jpeg")) entries.add(a);
            }
            if (models.isEmpty()||models.size()>256) throw new IOException("Invalid PMX count");
            String[] titles=new String[models.size()];
            for(int i=0;i<models.size();i++){
                String path=models.get(i).getName().replace('\\','/');
                String title=path.substring(path.lastIndexOf('/')+1,path.length()-4);
                if(title.endsWith("+"))title=title.substring(0,title.length()-1);
                titles[i]=title.isEmpty()?"造型 "+(i+1):title;
            }
            entries.addAll(0,models);
            out.writeBytes("MPK2");
            out.writeInt(Integer.reverseBytes(models.size()));
            long budget = 64*1024*1024;
            byte[] buf = new byte[32768];
            for (ZipEntry a : entries) {
                byte[] name = a.getName().getBytes(UTF_8);
                long remaining = a.getSize();
                if (remaining<0 || (budget-=remaining+name.length+8)<0) throw new IOException("Large archive");
                out.writeInt(Integer.reverseBytes(name.length));
                out.write(name);
                out.writeInt(Integer.reverseBytes((int)remaining));
                try (InputStream in = z.getInputStream(a)) {
                    int n;
                    while ((n=in.read(buf))>0) {
                        if ((remaining-=n)<0) throw new IOException("Invalid length");
                        out.write(buf,0,n);
                    }
                    if (remaining!=0) throw new EOFException();
                }
            }
            return titles;
        }
    }
}
