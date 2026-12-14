package meadow.isle;

import android.content.SharedPreferences;
import android.service.wallpaper.WallpaperService;
import android.view.*;
import android.os.SystemClock;

public final class IslandWallpaper extends WallpaperService {
    @Override public Engine onCreateEngine(){return new Island();}
    final class Island extends Engine implements SharedPreferences.OnSharedPreferenceChangeListener {
        Library lib;
        Scene scene;
        float startX,startY,initial;
        boolean moved;
        long last;
        int next=0;
        String model="";
        @Override public void onCreate(SurfaceHolder holder){
            super.onCreate(holder);
            lib=new Library(IslandWallpaper.this);
            scene=new Scene(IslandWallpaper.this,lib.wallpaper(),null);
            scene.full=true;
            lib.prefs.registerOnSharedPreferenceChangeListener(this);
            applySettings();setTouchEventsEnabled(true);
        }
        private void applySettings(){
            SharedPreferences p=lib.prefs;
            lib.reload();
            String file=lib.wallpaper();
            if(!file.equals(model)){scene.model(file);model=file;}
            scene.preferVulkan(p.getBoolean("vulkan",true));
            scene.theme=p.getInt("wallTheme",0);
            scene.place=p.getInt("wallPlace",0);
            scene.sun=p.getFloat("wallSun",0);
            scene.outlines=p.getBoolean("wallLines",true);
            scene.autoActions=p.getBoolean("autoActions",false);
            scene.zoom=p.getFloat("wallZoom",1);
            scene.panX=p.getFloat("wallPanX",0);
            scene.panY=p.getFloat("wallPanY",0);
            scene.pitch=p.getFloat("wallPitch",0);
            scene.yaw=p.getFloat("wallYaw",-.12f);
            scene.economy=p.getBoolean("eco",false);
            scene.fps=scene.economy?15:24;
        }
        @Override public void onSharedPreferenceChanged(SharedPreferences prefs,String key){
            if(scene!=null&&(key==null||key.startsWith("wall")||key.equals("eco")||key.equals("vulkan")||key.equals("autoActions")))applySettings();
        }
        @Override public void onSurfaceCreated(SurfaceHolder holder){super.onSurfaceCreated(holder);scene.surfaceCreated(holder);}
        @Override public void onSurfaceChanged(SurfaceHolder holder,int format,int width,int height){
            super.onSurfaceChanged(holder,format,width,height);
            scene.surfaceChanged(holder,format,width,height);
        }
        @Override public void onSurfaceDestroyed(SurfaceHolder holder){
            if(scene!=null)scene.surfaceDestroyed(holder);
            super.onSurfaceDestroyed(holder);
        }
        @Override public void onVisibilityChanged(boolean visible){if(scene!=null)scene.show(visible);}
        private void react(){
            long now=SystemClock.elapsedRealtime();
            if(now-last<450)return;
            last=now;scene.play(1+next++%6);
        }
        @Override public void onTouchEvent(MotionEvent e){
            if(scene==null)return;
            switch(e.getActionMasked()){
                case MotionEvent.ACTION_DOWN:
                    startX=e.getX();startY=e.getY();initial=scene.yaw;moved=false;break;
                case MotionEvent.ACTION_MOVE:
                    float dx=e.getX()-startX;
                    if(Math.hypot(dx,e.getY()-startY)>16)moved=true;
                    if(moved)scene.yaw=initial+dx*3.6f/Math.max(1,getSurfaceHolder().getSurfaceFrame().width());
                    break;
                case MotionEvent.ACTION_UP:if(!moved)react();break;
            }
        }
        @Override public android.os.Bundle onCommand(String action,int x,int y,int z,android.os.Bundle extras,boolean resultRequested){
            if(android.app.WallpaperManager.COMMAND_TAP.equals(action)&&scene!=null)react();
            return null;
        }
        @Override public void onDestroy(){
            if(lib!=null)lib.prefs.unregisterOnSharedPreferenceChangeListener(this);
            if(scene!=null){scene.dispose();scene=null;}
            super.onDestroy();
        }
    }
}
