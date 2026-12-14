package meadow.isle;

import android.app.*;
import android.content.*;
import android.content.res.*;
import android.graphics.*;
import android.graphics.drawable.*;
import android.net.Uri;
import android.os.*;
import android.text.TextUtils;
import android.view.*;
import android.widget.*;
import java.util.*;
import java.util.concurrent.*;
import static android.view.ViewGroup.LayoutParams.*;
import static android.view.Gravity.*;

/** Full-bleed 3D view with a compact, touch-sized action tray. */
public final class MainActivity extends Activity implements Scene.Listener {
    private static final int INK=0xff294e46,SUB=0xff608177,PAPER=0xfffffbee,GREEN=0xff218b76;
    private static final String[] TIMES={"晴日","黄昏","星夜"};
    private static final String[] PLACES={"花园","星海","摄影棚","月舟","田园"};
    private static final int[] THUMBS={R.drawable.garden,R.drawable.bay,R.drawable.studio,R.drawable.moon,R.drawable.farm};
    private static final String[] ACTIONS={"招手","跳跃","转圈","打盹","引蝶"};
    private static final int[] ACTION_IDS={1,2,3,4,6};
    private static final int[] ACTION_ICONS={Glyph.WAVE,Glyph.JUMP,Glyph.SPIN,Glyph.NAP,Glyph.WINGS};
    private static final int OPEN=41;
    private final ExecutorService importer=Executors.newSingleThreadExecutor();
    private Library library;
    private Library.Item current;
    private FrameLayout root;
    private Sheet activeSheet;
    private ImageView poster;
    private Scene scene;
    private LinearLayout top,tray,brand,actions;
    private Glyph modeIcon,timeIcon;
    private View addButton,resetButton;
    private TextView title,pager,busy,sceneName;
    private String[] clips={};
    private boolean busyModel=true,importing,wide;
    private int topInset,bottomInset,hInset,sequence;
    private int dp(float v){return Math.round(getResources().getDisplayMetrics().density*v);}
    private GradientDrawable plate(int color,int radius){
        GradientDrawable d=new GradientDrawable();d.setColor(color);d.setCornerRadius(dp(radius));return d;
    }
    private void tap(View v,int color,int radius,View.OnClickListener action){
        v.setBackground(new RippleDrawable(ColorStateList.valueOf(0x24227b67),plate(color,radius),null));
        v.setOnClickListener(action);v.setFocusable(true);
    }
    private LinearLayout row(boolean column){
        LinearLayout v=new LinearLayout(this);
        v.setGravity(CENTER);v.setOrientation(column?LinearLayout.VERTICAL:LinearLayout.HORIZONTAL);
        return v;
    }
    private TextView label(String text,float size,int color,boolean bold){
        TextView v=new TextView(this);
        v.setText(text);v.setIncludeFontPadding(false);v.setTextSize(size);v.setGravity(CENTER);
        v.setTextColor(color);v.getPaint().setFakeBoldText(bold);
        return v;
    }
    private LinearLayout.LayoutParams slot(int w,int h,float weight){
        return new LinearLayout.LayoutParams(w>0?dp(w):w,h>0?dp(h):h,weight);
    }
    private void gap(LinearLayout p,int w,int h){p.addView(new Space(this),slot(w,h,0));}
    private View button(LinearLayout p,int glyph,String alt,int color,int size,View.OnClickListener click){
        Glyph v=new Glyph(this,glyph);v.setContentDescription(alt);v.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_YES);
        int pad=dp((size-23)/2f);v.setPadding(0,0,0,0);
        FrameLayout box=new FrameLayout(this);box.setPadding(pad,pad,pad,pad);
        box.addView(v,MATCH_PARENT,MATCH_PARENT);tap(box,color,26,click);
        box.setContentDescription(alt);v.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        p.addView(box,slot(size,size,0));return box;
    }
    private void toast(String s){Toast.makeText(this,s,Toast.LENGTH_SHORT).show();}
    @Override public void onCreate(Bundle state){
        super.onCreate(state);
        if(Build.VERSION.SDK_INT>=30)getWindow().setDecorFitsSystemWindows(false);
        else getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN|
                View.SYSTEM_UI_FLAG_LAYOUT_STABLE|View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
        if(Build.VERSION.SDK_INT>=29)getWindow().setNavigationBarContrastEnforced(false);
        library=new Library(this);
        current=library.selected();
        scene=new Scene(this,current.file,this);
        scene.theme=library.prefs.getInt("theme",0);
        scene.place=library.prefs.getInt("place",0);
        scene.sun=library.prefs.getFloat("sun",0);
        scene.outlines=library.prefs.getBoolean("lines",true);
        scene.economy=library.prefs.getBoolean("eco",false);scene.fps=scene.economy?20:30;
        resetCamera();
        root=new FrameLayout(this);
        SurfaceView surface=new SurfaceView(this);
        surface.getHolder().addCallback(scene);
        surface.setOnTouchListener(new CameraTouch());
        root.addView(surface,MATCH_PARENT,MATCH_PARENT);
        poster=new ImageView(this);
        poster.setImageResource(THUMBS[scene.place]);
        poster.setScaleType(ImageView.ScaleType.CENTER_CROP);
        root.addView(poster,MATCH_PARENT,MATCH_PARENT);
        buildHeader();buildTray();
        busy=label("正在进入小屿…",14,PAPER,true);
        busy.setPadding(dp(20),dp(10),dp(20),dp(10));busy.setBackground(plate(0xcb28584c,26));
        root.addView(busy,new FrameLayout.LayoutParams(WRAP_CONTENT,WRAP_CONTENT,CENTER));
        root.setOnApplyWindowInsetsListener((v,i)->{
            topInset=i.getSystemWindowInsetTop();bottomInset=i.getSystemWindowInsetBottom();
            hInset=Math.max(i.getSystemWindowInsetLeft(),i.getSystemWindowInsetRight());
            position();return i;
        });
        root.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob)->{if(r-l!=or-ol||b-t!=ob-ot)position();});
        setContentView(root);
        refresh();
    }
    private void buildHeader(){
        top=row(false);root.addView(top);
        brand=row(false);brand.setPadding(dp(11),0,dp(15),0);brand.setBackground(plate(0xfafffbee,28));
        brand.addView(new Glyph(this,Glyph.LOGO),slot(30,30,0));gap(brand,5,0);
        brand.addView(label("友邻小屿",16,INK,true));
        top.addView(brand,slot(WRAP_CONTENT,42,0));
        top.addView(new Space(this),slot(0,1,1));
        resetButton=button(top,Glyph.RESET,"复位镜头",0xfafffbee,42,v->resetCamera());
        gap(top,9,0);
        addButton=button(top,Glyph.IMPORT,"导入模型",0xfafffbee,42,v->pick());
        gap(top,9,0);
        View mode=button(top,Glyph.ENTER,"纯净预览",0xfafffbee,42,v->toggle());
        modeIcon=(Glyph)((FrameLayout)mode).getChildAt(0);
    }
    private void buildTray(){
        tray=row(true);tray.setBackground(plate(0xfafffbee,30));
        tray.setElevation(dp(6));root.addView(tray);
        LinearLayout selector=row(false);tray.addView(selector,slot(MATCH_PARENT,43,0));
        button(selector,Glyph.PREV,"上一位友邻",0xfff0edda,39,v->cycle(-1));
        LinearLayout name=row(false);
        title=label(current.name,20,INK,true);title.setSingleLine();title.setEllipsize(TextUtils.TruncateAt.END);
        name.addView(title,slot(WRAP_CONTENT,WRAP_CONTENT,0));
        gap(name,6,0);name.addView(new Glyph(this,Glyph.DOWN),slot(14,14,0));
        LinearLayout center=row(true);center.addView(name);
        pager=label("",11,SUB,false);center.addView(pager);
        tap(center,Color.TRANSPARENT,18,v->models());
        selector.addView(center,slot(0,MATCH_PARENT,1));
        button(selector,Glyph.NEXT,"下一位友邻",0xfff0edda,39,v->cycle(1));
        actions=row(false);tray.addView(actions,slot(MATCH_PARENT,0,1));
        LinearLayout bar=row(false);tray.addView(bar,slot(MATCH_PARENT,48,0));
        LinearLayout light=row(false);
        timeIcon=new Glyph(this,Glyph.DAY+scene.theme);light.addView(timeIcon,slot(23,23,0));
        gap(light,6,0);sceneName=label("场景",14,INK,true);
        light.addView(sceneName);
        tap(light,0xfff4ebcd,25,v->options());
        bar.addView(light,slot(94,MATCH_PARENT,0));gap(bar,10,0);
        LinearLayout go=row(false);
        go.addView(new Glyph(this,Glyph.APPLY),slot(23,23,0));gap(go,6,0);
        go.addView(label("设为动态壁纸",15,Color.WHITE,true));
        tap(go,GREEN,25,v->applyWallpaper());bar.addView(go,slot(0,MATCH_PARENT,1));
    }
    private void position(){
        if(root.getHeight()<1)return;
        int w=root.getWidth(),h=root.getHeight();
        wide=w>h*1.16;
        FrameLayout.LayoutParams header=new FrameLayout.LayoutParams(MATCH_PARENT,dp(46),TOP);
        header.setMargins(dp(16)+hInset,topInset+dp(10),dp(16)+hInset,0);top.setLayoutParams(header);
        int usable=h-topInset-bottomInset;
        int height=Math.min(dp(227),Math.max(dp(183),Math.round(usable*.309f)));
        if(wide)height=Math.min(dp(214),usable-dp(82));
        int tw=Math.min(dp(wide?290:424),w-2*(dp(14)+hInset));
        FrameLayout.LayoutParams panel=new FrameLayout.LayoutParams(tw,height,BOTTOM|(wide?END:CENTER_HORIZONTAL));
        panel.setMargins(0,0,wide?hInset+dp(14):0,bottomInset+dp(12));
        tray.setLayoutParams(panel);tray.setPadding(dp(17),dp(12),dp(17),dp(14));
        title.setMaxWidth(tw-dp(155));
        scene.full=tray.getVisibility()!=View.VISIBLE;
        if(activeSheet!=null)activeSheet.positionSheet();
    }
    private void refresh(){
        title.setText(current.name);
        int index=library.index(current.file);
        pager.setText((index+1)+" / "+library.list.size()+"   ·   "+(current.local()?current.packed()?"MMD":"GLB":"小屿居民"));
        timeIcon.set(Glyph.DAY+scene.theme);
        actions.removeAllViews();
        boolean normal=!current.local()||current.packed();
        int n=normal?ACTIONS.length:Math.min(4,clips.length);
        int[] colors={0xffffe9bd,0xffffded0,0xffd6f0dd,0xffeae3fa,0xffd3f3fa};
        for(int i=0;i<n;i++){
            int k=i;
            LinearLayout item=row(true);
            FrameLayout tile=new FrameLayout(this);
            tile.setBackground(plate(colors[i],18));
            tile.addView(new Glyph(this,normal?ACTION_ICONS[i]:Glyph.PLAY),
                new FrameLayout.LayoutParams(dp(25),dp(25),CENTER));
            item.addView(tile,slot(37,37,0));gap(item,0,3);
            TextView caption=label(normal?ACTIONS[i]:clips[i],12,INK,true);
            caption.setSingleLine();caption.setEllipsize(TextUtils.TruncateAt.END);
            item.addView(caption,slot(MATCH_PARENT,17,0));
            tap(item,Color.TRANSPARENT,18,v->{
                v.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
                scene.play(normal?ACTION_IDS[k]:k);
            });
            actions.addView(item,slot(0,MATCH_PARENT,1));
        }
        if(n==0)actions.addView(label("这个 GLB 没有内嵌动作",13,SUB,false));
        if(!normal && clips.length>4){
            TextView more=label("更多",13,GREEN,true);tap(more,0xffd6f0dd,20,v->chooseClip());actions.addView(more,slot(46,40,0));
        }
    }
    private void cycle(int direction){
        int size=library.list.size();
        choose(library.list.get((library.index(current.file)+size+direction)%size));
    }
    private void choose(Library.Item item){
        current=item;clips=new String[0];busyModel=true;
        busy.setText("正在载入 "+item.name+"…");busy.setVisibility(View.VISIBLE);
        resetCamera();refresh();scene.model(item.file);
    }
    @Override public void loading(){
        poster.animate().cancel();
        poster.setImageResource(THUMBS[scene.place]);
        poster.setAlpha(1.f);
        poster.setVisibility(View.VISIBLE);
        if(!busyModel&&!importing){
            busy.setText("正在载入 "+current.name+"…");
            busy.setVisibility(View.VISIBLE);
        }
        busyModel=true;
    }
    @Override public void ready(String file,String[] names){
        if(!current.file.equals(file))return;
        clips=names;busyModel=false;
        if(poster.getVisibility()==View.VISIBLE)
            poster.animate().alpha(0).setDuration(180).withEndAction(()->poster.setVisibility(View.GONE)).start();
        busy.setVisibility(importing?View.VISIBLE:View.GONE);
        library.prefs.edit().putString("selected",file).apply();refresh();
    }
    @Override public void failed(String file,String detail){
        if(file.isEmpty()||file.equals("yunguo.mpk")){
            busy.setText("未能启动渲染，请检查显卡支持");busy.setVisibility(View.VISIBLE);return;
        }
        if(!file.equals(current.file))return;
        toast("模型无法显示，请检查骨骼、贴图和格式。可长按名称移除副本。");
        Library.Item previous=library.selected();
        if(file.equals(previous.file))previous=library.list.get(library.index("yunguo.mpk"));
        choose(previous);
    }
    private void resetCamera(){scene.yaw=-.18f;scene.pitch=scene.panX=scene.panY=0;scene.zoom=1;}
    private void toggle(){
        boolean hide=tray.getVisibility()==View.VISIBLE;
        for(View v:new View[]{tray,brand,addButton,resetButton})v.setVisibility(hide?View.GONE:View.VISIBLE);
        modeIcon.set(hide?Glyph.EXIT:Glyph.ENTER);
        ((View)modeIcon.getParent()).setContentDescription(hide?"显示操作栏":"纯净预览");
        scene.full=hide;
    }
    @Override public void onBackPressed(){
        if(activeSheet!=null)activeSheet.dismiss();
        else if(tray.getVisibility()!=View.VISIBLE)toggle();
        else super.onBackPressed();
    }
    private void applyWallpaper(){
        if(busyModel||importing){toast("请等模型载入完成");return;}
        library.prefs.edit().putString("wallpaper",current.file).putInt("wallTheme",scene.theme)
            .putInt("wallPlace",scene.place).putBoolean("wallLines",scene.outlines).putFloat("wallSun",scene.sun)
            .putFloat("wallPanX",scene.panX).putFloat("wallPanY",scene.panY)
            .putFloat("wallYaw",scene.yaw).putFloat("wallPitch",scene.pitch).putFloat("wallZoom",scene.zoom).apply();
        try{
            Intent intent=new Intent(WallpaperManager.ACTION_CHANGE_LIVE_WALLPAPER);
            intent.putExtra(WallpaperManager.EXTRA_LIVE_WALLPAPER_COMPONENT,new ComponentName(this,IslandWallpaper.class));
            startActivity(intent);
        }catch(ActivityNotFoundException|SecurityException ex){
            try{startActivity(new Intent(WallpaperManager.ACTION_LIVE_WALLPAPER_CHOOSER));}
            catch(ActivityNotFoundException|SecurityException ignored){toast("请在系统动态壁纸中选择「友邻小屿」");}
        }
    }
    private class CameraTouch implements View.OnTouchListener {
        float lastX,lastY,midX,midY;
        boolean pinch;
        final ScaleGestureDetector scale=new ScaleGestureDetector(MainActivity.this,new ScaleGestureDetector.SimpleOnScaleGestureListener(){
            @Override public boolean onScale(ScaleGestureDetector d){
                pinch=true;scene.zoom=Math.max(.72f,Math.min(2.55f,scene.zoom*d.getScaleFactor()));return true;
            }
        });
        final GestureDetector taps=new GestureDetector(MainActivity.this,new GestureDetector.SimpleOnGestureListener(){
            @Override public boolean onDown(MotionEvent e){return true;}
            @Override public boolean onDoubleTap(MotionEvent e){resetCamera();return true;}
            @Override public void onLongPress(MotionEvent e){
                if(!pinch&&!busyModel&&(current.packed()||!current.local())){
                    root.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS);
                    scene.play(5);
                }
            }
            @Override public boolean onSingleTapConfirmed(MotionEvent e){
                if(pinch||busyModel)return true;
                int count=clips.length;
                if(current.packed()||!current.local())scene.play(ACTION_IDS[sequence++%ACTIONS.length]);
                else if(count>0)scene.play(sequence++%count);
                return true;
            }
        });
        @Override public boolean onTouch(View view,MotionEvent e){
            scale.onTouchEvent(e);taps.onTouchEvent(e);
            if(e.getActionMasked()==MotionEvent.ACTION_DOWN)pinch=false;
            if(e.getPointerCount()>=2){
                float x=(e.getX(0)+e.getX(1))*.5f,y=(e.getY(0)+e.getY(1))*.5f;
                if(pinch && e.getActionMasked()==MotionEvent.ACTION_MOVE){
                    scene.panX=Math.max(-.43f,Math.min(.43f,scene.panX+(x-midX)/view.getWidth()));
                    scene.panY=Math.max(-.38f,Math.min(.38f,scene.panY+(y-midY)/view.getHeight()));
                }
                midX=x;midY=y;pinch=true;
            }else if(e.getActionMasked()==MotionEvent.ACTION_MOVE && !pinch){
                scene.yaw+=(e.getX()-lastX)*5.3f/view.getWidth();
                scene.pitch=Math.max(-.155f,Math.min(.366f,scene.pitch+(e.getY()-lastY)*.79f/view.getHeight()));
            }
            lastX=e.getX();lastY=e.getY();return true;
        }
    }
    // Keep the controls and preview in one window. A second dialog window
    // otherwise requires a focus hand-off and a second compositor surface.
    private class Sheet {
        final FrameLayout shade=new FrameLayout(MainActivity.this);
        final ScrollView scroll=new ScrollView(MainActivity.this);
        final LinearLayout content=row(true),head=row(false);
        boolean editor;
        Sheet(String heading){
            shade.setBackgroundColor(0x57302310);
            shade.setElevation(dp(10));
            shade.setOnClickListener(v->dismiss());
            shade.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
            if(Build.VERSION.SDK_INT>=28)scroll.setAccessibilityPaneTitle(heading);
            content.setClickable(true);
            scroll.addView(content);
            scroll.setOverScrollMode(View.OVER_SCROLL_IF_CONTENT_SCROLLS);
            shade.addView(scroll);
            content.setBackground(plate(PAPER,28));content.setPadding(dp(20),dp(16),dp(20),dp(18));
            TextView h=label(heading,20,INK,true);h.setGravity(START|CENTER_VERTICAL);
            head.addView(h,slot(0,42,1));
            button(head,Glyph.CLOSE,"关闭",0xffeeeddc,39,v->dismiss());
            content.addView(head,slot(MATCH_PARENT,46,0));gap(content,0,10);
        }
        void positionSheet(){
            int width=Math.max(1,Math.min(root.getWidth()-hInset*2,dp(480)));
            boolean side=wide&&editor;
            if(side)width=Math.min(dp(330),width);
            if(editor)scene.editorOffset=side?0:-.059f;
            FrameLayout.LayoutParams layout=new FrameLayout.LayoutParams(width,WRAP_CONTENT,BOTTOM|(side?END:CENTER_HORIZONTAL));
            layout.setMargins(0,topInset+dp(6),side?hInset+dp(10):0,bottomInset+(side?dp(6):0));
            scroll.setLayoutParams(layout);
        }
        void show(){
            if(activeSheet!=null)activeSheet.dismiss();
            activeSheet=this;
            scene.fps=editor?20:12;
            if(editor){
                top.setAlpha(0.f);tray.setAlpha(0.f);
                shade.setBackgroundColor(Color.TRANSPARENT);
            }
            top.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
            tray.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
            root.addView(shade,MATCH_PARENT,MATCH_PARENT);
            positionSheet();
            scroll.requestFocus();
        }
        void dismiss(){
            if(activeSheet!=this)return;
            activeSheet=null;
            root.removeView(shade);
            if(editor){
                scene.editorOffset=0;
                top.setAlpha(1.f);tray.setAlpha(1.f);
            }
            top.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_AUTO);
            tray.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_AUTO);
            scene.fps=scene.economy?20:30;
        }
        View option(int icon,String text,boolean selected,View.OnClickListener click){
            LinearLayout l=row(false);l.setPadding(dp(14),0,dp(12),0);
            l.addView(new Glyph(MainActivity.this,icon),slot(25,25,0));gap(l,12,0);
            TextView t=label(text,15,INK,true);
            t.setSingleLine();t.setEllipsize(TextUtils.TruncateAt.END);t.setGravity(CENTER_VERTICAL|START);
            l.addView(t,slot(0,MATCH_PARENT,1));
            if(selected)l.addView(label("已选",13,GREEN,true));
            else l.addView(new Glyph(MainActivity.this,Glyph.NEXT),slot(16,16,0));
            tap(l,selected?0xffd6f0df:0xfff3efdf,15,click);
            content.addView(l,slot(MATCH_PARENT,50,0));gap(content,0,8);
            return l;
        }
        void note(String text){
            TextView t=label(text,13,SUB,false);t.setGravity(START);t.setLineSpacing(dp(3),1);
            t.setPadding(dp(4),dp(6),dp(4),dp(9));content.addView(t,slot(MATCH_PARENT,WRAP_CONTENT,0));
        }
    }
    private void models(){
        Sheet s=new Sheet("选择友邻");
        boolean hasLocal=false;
        for(Library.Item item:library.list){
            if(item.local())hasLocal=true;
            View option=s.option(item.local()?Glyph.LEAF:Glyph.LOGO,item.name,current.file.equals(item.file),v->{s.dismiss();choose(item);});
            if(item.local())option.setOnLongClickListener(v->{s.dismiss();confirmRemove(item);return true;});
        }
        s.option(Glyph.IMPORT,"从文件导入",false,v->{s.dismiss();pick();});
        s.note("拖动旋转，双指平移或缩放，双击复位。轻触互动，长按可摸摸头。");
        if(hasLocal)s.note("长按列表中已导入的名字，可以移除本机副本。");
        if(current.local()){
            Library.Item item=current;
            s.option(Glyph.CLOSE,"移除「"+item.name+"」",false,v->{s.dismiss();confirmRemove(item);});
        }
        s.show();
    }
    private void confirmRemove(Library.Item item){
        new AlertDialog.Builder(this).setTitle("移除「"+item.name+"」？")
            .setMessage("仅清除应用内的副本。若正在用作壁纸，桌面会切回云果。")
            .setPositiveButton("移除",(a,b)->{
                library.remove(item);
                if(current.file.equals(item.file))choose(library.selected());
                else refresh();
            })
            .setNegativeButton("取消",null).show();
    }
    private Switch toggleRow(Sheet sheet,String text,boolean checked,CompoundButton.OnCheckedChangeListener action){
        Switch sw=new Switch(this);
        sw.setText(text);sw.setTextSize(15);sw.setTextColor(INK);
        sw.setPadding(dp(6),0,dp(6),0);sw.setChecked(checked);sw.setOnCheckedChangeListener(action);
        sheet.content.addView(sw,slot(MATCH_PARENT,44,0));return sw;
    }
    private void options(){
        Sheet s=new Sheet("小屿光景");
        s.editor=true;
        s.content.setPadding(dp(14),dp(9),dp(14),dp(10));
        s.head.removeAllViews();
        TextView environment=label("场景与光照",14,INK,true);
        TextView renderer=label("画面与壁纸",14,INK,true);
        TextView done=label("完成",14,Color.WHITE,true);
        tap(done,GREEN,24,v->s.dismiss());
        s.head.addView(environment,slot(0,38,1));
        gap(s.head,4,0);s.head.addView(renderer,slot(0,38,1));
        gap(s.head,12,0);s.head.addView(done,slot(65,38,0));
        final int first=s.content.getChildCount();
        LinearLayout places=row(false),lights=row(false);
        s.content.addView(places,slot(MATCH_PARENT,78,0));gap(s.content,0,9);
        s.content.addView(lights,slot(MATCH_PARENT,42,0));gap(s.content,0,6);
        // Keep stable saved IDs while grouping the two outdoor water scenes together.
        int[] order={0,4,1,3,2};
        final Runnable update=()->{
            for(int i=0;i<order.length;i++){
                View tab=places.getChildAt(i);
                tab.setBackground(plate(scene.place==order[i]?0xffabe3cf:0xfff1edde,16));
                tab.setSelected(scene.place==order[i]);
            }
            for(int i=0;i<TIMES.length;i++){
                View sun=lights.getChildAt(i);
                sun.setBackground(plate(scene.theme==i?0xffabe3cf:0xfff1edde,16));
                sun.setSelected(scene.theme==i);
            }
            timeIcon.set(Glyph.DAY+scene.theme);
        };
        for(int k:order){
            LinearLayout place=row(true);
            ImageView shot=new ImageView(this);shot.setImageResource(THUMBS[k]);
            shot.setBackground(plate(Color.WHITE,12));shot.setClipToOutline(true);
            shot.setScaleType(ImageView.ScaleType.CENTER_CROP);
            place.setPadding(dp(4),dp(4),dp(4),dp(3));
            place.addView(shot,slot(MATCH_PARENT,0,1));
            place.addView(label(PLACES[k],13,INK,true),slot(MATCH_PARENT,25,0));
            place.setOnClickListener(v->{
                if(scene.place!=k){
                    scene.place=k;
                    if(k==1||k==3)scene.theme=2;
                    else if(k==0||k==4)scene.theme=0;
                    library.prefs.edit().putInt("place",k).putInt("theme",scene.theme).apply();
                }
                update.run();
            });
            LinearLayout.LayoutParams card=slot(0,MATCH_PARENT,1);
            card.setMargins(dp(2),0,dp(2),0);places.addView(place,card);
        }
        for(int i=0;i<TIMES.length;i++){
            int k=i;
            LinearLayout light=row(false);light.addView(new Glyph(this,Glyph.DAY+i),slot(23,23,0));
            gap(light,4,0);light.addView(label(TIMES[i],13,INK,true));
            light.setOnClickListener(v->{
                scene.theme=k;library.prefs.edit().putInt("theme",k).apply();update.run();
            });
            LinearLayout.LayoutParams cell=slot(0,MATCH_PARENT,1);
            cell.setMargins(dp(3),0,dp(3),0);lights.addView(light,cell);
        }
        update.run();
        LinearLayout adjust=row(false);
        adjust.addView(label("光照方向",14,INK,true),slot(74,MATCH_PARENT,0));
        SeekBar seek=new SeekBar(this);seek.setContentDescription("光照方向");seek.setMax(360);seek.setProgress(180+Math.round((float)Math.toDegrees(scene.sun)));
        seek.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            @Override public void onProgressChanged(SeekBar bar,int value,boolean user){scene.sun=(float)Math.toRadians(value-180);}
            @Override public void onStartTrackingTouch(SeekBar bar){}
            @Override public void onStopTrackingTouch(SeekBar bar){library.prefs.edit().putFloat("sun",scene.sun).apply();}
        });
        adjust.addView(seek,slot(0,MATCH_PARENT,1));
        button(adjust,Glyph.RESET,"重置光照方向",0xfff1edde,39,v->{seek.setProgress(180);library.prefs.edit().putFloat("sun",0).apply();});
        s.content.addView(adjust,slot(MATCH_PARENT,42,0));
        final int split=s.content.getChildCount();
        toggleRow(s,"角色描边",scene.outlines,(v,checked)->{
            scene.outlines=checked;library.prefs.edit().putBoolean("lines",checked).apply();
        });
        toggleRow(s,"桌面随机互动",library.prefs.getBoolean("autoActions",false),(v,checked)->
            library.prefs.edit().putBoolean("autoActions",checked).apply());
        toggleRow(s,"省电模式",scene.economy,(v,checked)->{
            library.prefs.edit().putBoolean("eco",checked).apply();scene.economy=checked;
        });
        toggleRow(s,"优先使用 Vulkan",library.prefs.getBoolean("vulkan",true),(v,checked)->{
            library.prefs.edit().putBoolean("vulkan",checked).apply();
            s.dismiss();
            busy.setText("正在切换渲染器…");busyModel=true;
            busy.setVisibility(View.VISIBLE);
            loading();
            scene.preferVulkan(checked);
        });
        s.note("当前使用 "+scene.api+"。省电模式会简化阴影，关闭倒影、辉光和景深，桌面上限降至 15 帧。壁纸不可见时暂停渲染。");
        View.OnClickListener tab=v->{
            boolean tuning=v==environment;
            for(int i=first;i<s.content.getChildCount();i++)
                s.content.getChildAt(i).setVisibility((i<split)==tuning?View.VISIBLE:View.GONE);
            for(TextView tabView:new TextView[]{environment,renderer}){
                tabView.setSelected(tabView==v);
                tabView.setBackground(plate(tabView==v?0xffabe3cf:0xfff1edde,19));
            }
            s.scroll.scrollTo(0,0);
        };
        environment.setOnClickListener(tab);renderer.setOnClickListener(tab);
        tab.onClick(environment);
        s.show();
    }
    private void chooseClip(){
        Sheet s=new Sheet("模型动作");
        for(int i=0;i<clips.length;i++){
            int k=i;s.option(Glyph.PLAY,clips[i],false,v->{s.dismiss();scene.play(k);});
        }
        s.show();
    }
    private void pick(){
        if(importing)return;
        Sheet s=new Sheet("导入友邻");
        s.note("选择包含 PMX 和贴图的原始 ZIP，或带内嵌贴图的 GLB。可一次选择多个文件，每个不超过 64 MB。");
        s.note("同一压缩包里的多套造型会分别列出，共用一份贴图。");
        s.note("文件只保存在本机。请遵守模型作者的使用范围与署名要求。");
        s.option(Glyph.IMPORT,"选择 ZIP 或 GLB",false,v->{
            s.dismiss();
            Intent request=new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*").addCategory(Intent.CATEGORY_OPENABLE);
            request.putExtra(Intent.EXTRA_ALLOW_MULTIPLE,true);
            try{startActivityForResult(request,OPEN);}
            catch(ActivityNotFoundException e){toast("当前系统没有文件选择器");}
        });
        s.show();
    }
    @Override protected void onActivityResult(int request,int result,Intent data){
        super.onActivityResult(request,result,data);
        if(request!=OPEN||result!=RESULT_OK||data==null)return;
        List<Uri> files=new ArrayList<>();
        if(data.getClipData()!=null){
            ClipData c=data.getClipData();
            for(int i=0;i<c.getItemCount();i++)files.add(c.getItemAt(i).getUri());
        }else if(data.getData()!=null)files.add(data.getData());
        if(files.isEmpty())return;
        importing=true;busy.setText("正在导入 "+files.size()+" 个文件…");busy.setVisibility(View.VISIBLE);
        importer.execute(()->{
            List<Library.Item> added=new ArrayList<>();
            int rejected=0;
            for(Uri uri:files){
                try{added.addAll(library.ingest(getContentResolver(),uri));}
                catch(Exception ex){rejected++;android.util.Log.w("Meadow","Import failed",ex);}
            }
            final int failed=rejected;
            runOnUiThread(()->{
                importing=false;
                for(Library.Item item:added)library.add(item);
                if(isDestroyed())return;
                if(!added.isEmpty())choose(added.get(0));
                else if(!busyModel)busy.setVisibility(View.GONE);
                if(failed>0)toast("有 "+failed+" 个文件无法导入，请检查格式和大小");
                else toast("已载入 "+added.size()+" 套造型");
            });
        });
    }
    @Override protected void onResume(){super.onResume();scene.show(true);}
    @Override protected void onPause(){scene.show(false);super.onPause();}
    @Override protected void onDestroy(){scene.dispose();importer.shutdown();super.onDestroy();}
}
