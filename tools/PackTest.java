package meadow.isle;
import java.io.File;
public class PackTest {
    public static void main(String[] args)throws Exception{
        int i=0;
        for(String name:args){
            String key="build/"+i+++".mpk";
            String[] choices=Pack.convert(new File(name),new File(key));
            for(int index=0;index<choices.length;index++){
                String path=Pack.entry(key,index);
                if(Pack.variant(path)!=index||!key.equals(Pack.storage(path)))throw new AssertionError(path);
                System.err.println(choices[index]+"  "+path);
                System.out.println(path);
            }
        }
    }
}
