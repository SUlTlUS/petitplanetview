package meadow.isle;

import android.content.Context;
import android.graphics.*;
import android.view.View;

/** Resolution-independent art for the action dock. */
final class Glyph extends View {
    static final int LOGO=0,IMPORT=1,ENTER=2,EXIT=3,PREV=4,NEXT=5,WAVE=6,JUMP=7,SPIN=8,NAP=9,
        APPLY=10,DAY=11,EVENING=12,NIGHT=13,DOWN=14,RESET=15,PLAY=16,LEAF=17,CLOSE=18,WINGS=19;
    private int kind;
    private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
    private static final int INK=0xff31574f,WHITE=0xfffffff6;
    Glyph(Context context,int type){
        super(context);kind=type;
        p.setStrokeCap(Paint.Cap.ROUND);p.setStrokeJoin(Paint.Join.ROUND);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
    }
    void set(int type){kind=type;invalidate();}
    private void paint(int color,float thickness){
        p.setColor(color);p.setStyle(thickness>0?Paint.Style.STROKE:Paint.Style.FILL);p.setStrokeWidth(thickness);
    }
    private void line(Canvas c,int color,float width,float... v){
        paint(color,width);Path path=new Path();path.moveTo(v[0],v[1]);
        for(int i=2;i<v.length;i+=2)path.lineTo(v[i],v[i+1]);
        if(width==0)path.close();c.drawPath(path,p);
    }
    private void star(Canvas c,float x,float y,float rad,int color){
        paint(color,0);Path a=new Path();
        for(int j=0;j<10;j++){
            double angle=j*Math.PI/5;float r=j%2==0?rad:rad*.54f;
            float u=x+(float)Math.sin(angle)*r,v=y-(float)Math.cos(angle)*r;
            if(j==0)a.moveTo(u,v);else a.lineTo(u,v);
        }
        a.close();c.drawPath(a,p);
    }
    @Override protected void onDraw(Canvas c){
        float k=Math.min(getWidth(),getHeight())/32f;
        c.translate((getWidth()-32*k)*.5f,(getHeight()-32*k)*.5f);c.scale(k,k);
        switch(kind){
        case LOGO:
            paint(0xffffbd44,0);c.drawCircle(16,18,10,p);
            paint(0xff38a584,0);c.drawOval(2,17,30,29,p);
            paint(0xff9dcc50,0);c.drawOval(6,15,23,24,p);
            line(c,INK,1.8f,16,19,16,11);
            c.save();c.rotate(-34,21,8);paint(0xff188874,0);c.drawOval(13,4,30,12,p);c.restore();
            c.save();c.rotate(27,10,9);paint(0xff59b458,0);c.drawOval(3,6,17,13,p);c.restore();
            star(c,23,20,4,WHITE);break;
        case IMPORT:
            line(c,INK,2.5f,4,12,4,8,6,6,13,6,16,10,26,10,28,12,28,24,26,26,6,26,4,24,4,12);
            line(c,INK,2.5f,12,18,20,18);line(c,INK,2.5f,16,14,16,22);break;
        case ENTER:case EXIT:
            for(int i=0;i<4;i++){
                if(kind==ENTER)line(c,INK,2.9f,5,12,5,5,12,5);
                else line(c,INK,2.9f,5,12,12,12,12,5);
                c.rotate(90,16,16);
            }break;
        case PREV:case NEXT:case DOWN:
            if(kind==PREV)c.rotate(180,16,16);if(kind==DOWN)c.rotate(90,16,16);
            line(c,INK,3.5f,12,7,21,16,12,25);break;
        case WAVE:
            c.rotate(-17,16,16);
            paint(0xfff08a34,0);c.drawRoundRect(7,12,25,30,9,9,p);
            paint(0xffffb345,0);c.drawRoundRect(7,11,25,28,8,8,p);
            for(int i=0;i<4;i++){
                float x=7.5f+i*4.4f;line(c,0xffffae40,3.8f,x,15,x,i==1?4:6+Math.abs(i-1)*.6f);
            }
            line(c,0xffffb345,5,10,22,4,14);
            paint(0xffdf7934,1.4f);c.drawArc(4,17,15,28,261,94,false,p);
            paint(0xffe97e2f,1.65f);c.drawArc(-1,4,9,17,174,63,false,p);c.drawArc(21,3,32,18,307,61,false,p);break;
        case JUMP:
            star(c,16,15,14.9f,0xffff8568);star(c,16,14,12.7f,0xffffa477);
            paint(0xff844731,0);c.drawCircle(13,14,1.2f,p);c.drawCircle(19,14,1.2f,p);
            paint(0xff844731,1.35f);c.drawArc(14,15,18,18,0,180,false,p);
            line(c,0xffed7d60,1.7f,4,25,4,21);line(c,0xffed7d60,1.7f,28,26,28,20);break;
        case SPIN:
            c.rotate(-19,16,16);paint(0xff45ae91,3.1f);c.drawArc(3,9,29,23,52,279,false,p);
            line(c,0xff45ae91,0,15,18,23,22,15,27);star(c,15,13,6.4f,0xff70c278);star(c,25,5,3.8f,0xffffba42);break;
        case NAP:case NIGHT:
            paint(0xff8278c2,0);Path moon=new Path();
            moon.moveTo(15,3);moon.cubicTo(-4,6,0,31,18,29);moon.quadTo(27,28,29,19);
            moon.cubicTo(18,25,9,14,15,3);c.drawPath(moon,p);
            star(c,23,8,5.2f,0xffffb841);star(c,19,15,2.7f,0xfff6ac42);break;
        case APPLY:
            paint(WHITE,2.1f);c.drawRoundRect(6,3,26,29,4,4,p);
            line(c,WHITE,2.1f,7,22,13,14,17,19,21,16,25,20);
            paint(WHITE,0);c.drawCircle(20,9,2.5f,p);line(c,WHITE,1.8f,14,25,18,25);break;
        case DAY:
            paint(0xffffae2e,0);c.drawCircle(16,16,8,p);
            for(int j=0;j<8;j++){line(c,0xffe89023,2.7f,16,2.5f,16,5);c.rotate(45,16,16);}break;
        case EVENING:
            paint(0xfffa8461,0);c.drawArc(5,7,27,29,180,180,false,p);
            line(c,0xffd66a4c,2.6f,3,19,29,19);line(c,0xffe29244,2.4f,9,24,23,24);break;
        case RESET:
            paint(INK,2.6f);c.drawArc(6,6,26,26,212,302,false,p);
            line(c,INK,2.6f,7,4,7,12,15,12);break;
        case PLAY:line(c,0xff348f80,0,9,5,27,16,9,27);break;
        case WINGS:
            c.rotate(-16,16,16);
            for(int side:new int[]{-1,1}){
                c.save();c.scale(side,1,16,16);
                paint(0xff2395b6,0);c.drawOval(15,14,26,26,p);
                Path wing=new Path();wing.moveTo(16,18);
                wing.cubicTo(18,5,31,2,30,10);wing.cubicTo(29,19,24,21,16,18);
                paint(0xff42c1cc,0);c.drawPath(wing,p);
                paint(0xfff3ffff,0);c.drawCircle(25,11.5f,1.85f,p);
                line(c,INK,1.45f,16,14,19,8,21,7);c.restore();
            }
            line(c,INK,2.8f,16,13,16,22);break;
        case LEAF:
            c.rotate(-46,16,16);paint(0xff42a17d,0);c.drawOval(4,8,29,24,p);
            line(c,WHITE,1.5f,4,17,20,16);break;
        case CLOSE:line(c,INK,2.8f,7,7,25,25);line(c,INK,2.8f,25,7,7,25);break;
        }
    }
}
