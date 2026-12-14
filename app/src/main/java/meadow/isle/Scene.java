package meadow.isle;

import android.content.Context;
import android.content.res.AssetManager;
import android.opengl.*;
import android.os.*;
import android.util.Log;
import android.view.Surface;
import android.view.SurfaceHolder;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.nio.charset.StandardCharsets;
import static android.opengl.EGL14.*;

/** One Vulkan swapchain or EGL context per surface. Only the render thread calls native code. */
final class Scene implements SurfaceHolder.Callback {
    static { System.loadLibrary("meadow"); }
    private static native long create(AssetManager manager,Surface nativeWindow);
    private static native byte[][] select(long handle, String file, boolean local,int variant);
    private static native boolean prime(long handle,int w,int h,int scene,int light);
    private static native void frame(long handle, int w, int h, float clock, float yaw, float pitch,
            float zoom, int theme, boolean full, int action, boolean economy, int place, boolean outlines, float sun, float panX, float panY);
    private static native void release(long handle);

    interface Listener {
        void loading();
        void ready(String file,String[] clips);
        void failed(String file,String detail);
    }
    final HandlerThread thread = new HandlerThread("MeadowRender");
    final Handler worker, main = new Handler(Looper.getMainLooper());
    private final AssetManager assets;
    private final Listener listener;
    private long handle, previous;
    private int width, height;
    private float clock;
    private boolean attached,newModel,needsPreview;
    private volatile boolean visible;
    private volatile int generation;
    private int boundGeneration;
    private volatile Surface live;
    private int retries;
    private boolean usingVulkan,vulkanFailed;
    private volatile boolean preferVulkan;
    volatile String api="正在初始化";
    private long animationAt;
    volatile boolean autoActions;
    private EGLDisplay display = EGL_NO_DISPLAY;
    private EGLSurface window = EGL_NO_SURFACE;
    private EGLContext context = EGL_NO_CONTEXT;
    private String loaded = "", rejected = "";
    private volatile String target;
    volatile float yaw, pitch, panX, panY, editorOffset, zoom = 1;
    volatile boolean full, economy;
    volatile int theme,place;
    volatile float sun;
    volatile boolean outlines=true;
    volatile int action = -1;
    volatile int fps = 30;
    volatile boolean disposed;
    Scene(Context app,String initial,Listener callback) {
        listener=callback;target=initial;
        preferVulkan=app.getSharedPreferences("meadow",Context.MODE_PRIVATE).getBoolean("vulkan",true);
        assets=app.getApplicationContext().getAssets();
        thread.start();worker=new Handler(thread.getLooper());
    }
    private void init(Surface surface,int version) {
        if(disposed||generation!=version||surface==null||!surface.isValid())return;
        boundGeneration=version;
        closeRenderer();
        if(preferVulkan&&!vulkanFailed){
            try{
                handle=create(assets,surface);
                usingVulkan=true;
                activated();
                return;
            }catch(RuntimeException ex){
                vulkanFailed=true;
                Log.w("Meadow","Vulkan initialization failed, trying OpenGL ES: "+ex.getMessage());
                if(!hasWindow())return;
            }
        }
        try {
            display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
            int[] versions = new int[2];
            if(display==EGL_NO_DISPLAY||!eglInitialize(display,versions,0,versions,1))throw new IllegalStateException("EGL display");
            EGLConfig[] configs = new EGLConfig[1];
            int[] attributes={EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RENDERABLE_TYPE,0x40,EGL_NONE};
            int[] count=new int[1];
            if(!eglChooseConfig(display,attributes,0,configs,0,1,count,0)||count[0]<1)throw new IllegalStateException("EGL config");
            context=eglCreateContext(display,configs[0],EGL_NO_CONTEXT,new int[]{EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE},0);
            window=eglCreateWindowSurface(display,configs[0],surface,new int[]{EGL_NONE},0);
            if(window==EGL_NO_SURFACE || context==EGL_NO_CONTEXT || !eglMakeCurrent(display,window,window,context))
                throw new IllegalStateException("EGL surface " + eglGetError());
            handle=create(assets,null);
            activated();
        } catch(RuntimeException ex) {
            recover(ex);
        }
    }
    private void activated(){
        api=usingVulkan?"Vulkan":"OpenGL ES 3.0";
        attached=true;loaded=rejected="";previous=0;
        needsPreview=listener==null;
        wake();
    }
    void preferVulkan(boolean on){
        if(preferVulkan==on)return;
        preferVulkan=on;
        worker.post(()->{
            vulkanFailed=false;
            closeRenderer();
            if(visible&&live!=null&&live.isValid())init(live,generation);
        });
    }
    private boolean hasWindow(){
        Surface s=live;
        return !disposed && boundGeneration==generation && s!=null && s.isValid();
    }
    private void recover(RuntimeException ex){
        boolean vk=usingVulkan;
        closeRenderer();
        if(!hasWindow()||!visible)return;
        int version=boundGeneration;
        if(vk){
            vulkanFailed=true;
            Log.w("Meadow","Vulkan frame failed, trying OpenGL ES: "+ex.getMessage());
            worker.post(()->{if(visible&&hasWindow())init(live,version);});
        }else if(ex instanceof IllegalStateException && retries++<2){
            worker.postDelayed(()->{if(visible&&hasWindow())init(live,version);},180);
        }else exception("",ex);
    }
    private void exception(String file,RuntimeException ex) {
        Log.e("Meadow","Cannot render "+file,ex);
        if(listener!=null)main.post(()->{if(!disposed)listener.failed(file,ex.getMessage());});
    }
    private String[] clips;
    private final Runnable loop = new Runnable(){
        @Override public void run(){
            if(!visible||!hasWindow()||!attached||width<1||height<1)return;
            long then=SystemClock.uptimeMillis();
            String path=target;
            if(needsPreview){
                needsPreview=false;
                try{
                    if(prime(handle,width,height,place,theme)&&!usingVulkan&&hasWindow())
                        eglSwapBuffers(display,window);
                }catch(RuntimeException ex){recover(ex);return;}
                if(!hasWindow()||!visible)return;
            }
            if(!loaded.equals(path)&&!rejected.equals(path)){
                try {
                    byte[][] bytes=select(handle,Pack.storage(path),path.startsWith("/"),Pack.variant(path));
                    clips=new String[bytes.length];
                    for(int i=0;i<bytes.length;i++)clips[i]=new String(bytes[i],StandardCharsets.UTF_8);
                    loaded=path;rejected="";action=-1;newModel=true;
                }catch(RuntimeException ex){
                    if(usingVulkan){recover(ex);return;}
                    rejected=path;exception(path,ex);
                    if(loaded.isEmpty()&&!path.equals("yunguo.mpk")){
                        if(path.equals(target))target="yunguo.mpk";
                        wake();
                        return;
                    }
                }
            }
            if(loaded.isEmpty())return;
            try{
                if(previous!=0)clock+=Math.min(0.15f,(then-previous)*.001f);
                previous=then;
                int play=action;action=-1;
                if(then>animationAt){
                    animationAt=then+24000+(int)(Math.random()*18000);
                    if(autoActions && play<0 && clips.length>1 && !newModel)
                        play=1+(int)(Math.random()*(clips.length-1));
                }
                if(!visible||!hasWindow())return;
                frame(handle,width,height,clock,yaw,pitch,zoom,theme,full,play,economy,place,outlines,sun,panX,panY+editorOffset);
                if(!visible||!hasWindow())return;
                if(!usingVulkan&&!eglSwapBuffers(display,window))throw new IllegalStateException("EGL swap " + eglGetError());
                retries=0;
                if(newModel){
                    newModel=false;
                    Log.i("Meadow","Frame ready "+api+" "+loaded+" "+width+"x"+height);
                    if(listener!=null){
                        String name=loaded;String[] actions=clips;
                        main.post(()->{if(!disposed&&name.equals(target))listener.ready(name,actions);});
                    }
                }
                worker.postAtTime(this,Math.max(then+1000/Math.max(1,fps),SystemClock.uptimeMillis()+1));
            } catch(RuntimeException ex) {
                recover(ex);
            }
        }
    };
    private void wake(){
        worker.removeCallbacks(loop);
        if(visible&&attached)worker.post(loop);
    }
    void show(boolean on){
        visible=on;
        worker.post(()->{
            previous=0;
            if(on)animationAt=SystemClock.uptimeMillis()+20000;
            if(on&&!attached&&live!=null&&live.isValid())init(live,generation);
            else wake();
        });
    }
    void model(String file){
        target=file;
        worker.post(()->{
            rejected="";
            if(loaded.equals(target))newModel=true;
            wake();
        });
    }
    void play(int index){
        worker.post(()->{
            if(clips==null||clips.length==0)return;
            action=index%clips.length;
            wake();
        });
    }
    @Override public void surfaceCreated(SurfaceHolder holder){
        if(listener!=null&&!disposed)listener.loading();
        final Surface s=holder.getSurface();
        live=s;
        final int version=++generation;
        worker.post(()->{if(!attached||boundGeneration!=version)init(s,version);});
    }
    @Override public void surfaceChanged(SurfaceHolder holder,int format,int w,int h){
        worker.post(()->{width=w;height=h;wake();});
    }
    @Override public void surfaceDestroyed(SurfaceHolder holder){
        generation++;live=null;
        final CountDownLatch done=new CountDownLatch(1);
        if(worker.post(()->{try{closeRenderer();width=height=0;}finally{done.countDown();}})){
            try { done.await(1600,TimeUnit.MILLISECONDS); }
            catch(InterruptedException e){Thread.currentThread().interrupt();}
        }
    }
    private void closeRenderer(){
        worker.removeCallbacks(loop);
        attached=false;usingVulkan=false;
        if(handle!=0){release(handle);handle=0;}
        if(display!=EGL_NO_DISPLAY){
            eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
            if(window!=EGL_NO_SURFACE)eglDestroySurface(display,window);
            if(context!=EGL_NO_CONTEXT)eglDestroyContext(display,context);
            eglTerminate(display);eglReleaseThread();
            window=EGL_NO_SURFACE;context=EGL_NO_CONTEXT;display=EGL_NO_DISPLAY;
        }
    }
    void dispose(){
        disposed=true;generation++;live=null;
        worker.post(()->{closeRenderer();thread.quitSafely();});
    }
}
