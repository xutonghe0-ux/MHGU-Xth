package com.mhgu.xth;

import android.app.AlertDialog;
import android.content.Context;
import android.graphics.*;
import android.graphics.drawable.Drawable;
import android.view.*;
import android.widget.*;

public final class HunterUi {
    private static final int GOLD=0xffffdf81, INK=0xfff8ecd1, PANEL=0xff40372c, DARK=0xff1c1713;

    public static Drawable plate(Context context, int fill, boolean frame) {
        return new Plate(context.getResources().getDisplayMetrics().density,fill,frame);
    }

    private static final class Plate extends Drawable {
        final float d;
        final int fill;
        final boolean frame;
        final Paint paint=new Paint(Paint.ANTI_ALIAS_FLAG);
        final Path path=new Path();
        int alpha=255;
        Plate(float density,int color,boolean outer) { d=density; fill=color; frame=outer; }
        public int getOpacity(){return PixelFormat.TRANSLUCENT;}
        public void setAlpha(int a){alpha=a;invalidateSelf();}
        public void setColorFilter(ColorFilter f){paint.setColorFilter(f);invalidateSelf();}
        public boolean isStateful(){return !frame;}
        protected boolean onStateChange(int[] state){invalidateSelf();return true;}
        void color(int c){paint.setColor(c);paint.setAlpha(alpha*Color.alpha(c)/255);}
        public void draw(Canvas canvas){
            Rect b=getBounds();
            float x=b.left+2*d,y=b.top+2*d,r=b.right-2*d,t=b.bottom-2*d;
            if(r<=x||t<=y)return;
            float k=Math.min((frame?8:5)*d,Math.min(t-y,r-x)*.22f);
            boolean hot=false;
            if(!frame)for(int i:getState())if(i==android.R.attr.state_pressed||i==android.R.attr.state_focused)hot=true;
            path.rewind();
            path.moveTo(x+k,y);path.lineTo(r-k,y);path.lineTo(r,y+k);path.lineTo(r,t-k);
            path.lineTo(r-k,t);path.lineTo(x+k,t);path.lineTo(x,t-k);path.lineTo(x,y+k);path.close();
            paint.setStyle(Paint.Style.FILL);
            color(hot?0xff855a22:fill);canvas.drawPath(path,paint);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(3*d);color(0xff130f0a);canvas.drawPath(path,paint);
            paint.setStrokeWidth(1.1f*d);color(GOLD);canvas.drawPath(path,paint);
            if(!frame)return;
            color(INK);paint.setStrokeWidth(1.6f*d);
            for(float a=x+k;a+4*d<r-k;a+=9*d){
                canvas.drawLine(a,y,a+4*d,y,paint);canvas.drawLine(a,t,a+4*d,t,paint);
            }
            color(0xffebc976);paint.setStrokeWidth(d);
            for(int sign=-1;sign<=1;sign+=2){
                float edge=sign==1?x:r, u=d*sign;
                path.rewind();
                for(float a=y+k;a+7*d<t-k;a+=9*d){
                    path.moveTo(edge+u,a);path.lineTo(edge+7*u,a);path.lineTo(edge+7*u,a+7*d);
                    path.lineTo(edge+u,a+7*d);path.lineTo(edge+u,a+2*d);path.lineTo(edge+5*u,a+2*d);
                    path.lineTo(edge+5*u,a+5*d);path.lineTo(edge+3*u,a+5*d);
                }
                canvas.drawPath(path,paint);
            }
        }
    }

    private static android.graphics.drawable.GradientDrawable rule(View list) {
        float density=list.getResources().getDisplayMetrics().density;
        android.graphics.drawable.GradientDrawable line=new android.graphics.drawable.GradientDrawable();
        line.setColor(0x99d5af65);
        line.setSize(1,Math.max(1,Math.round(density*.85f)));
        return line;
    }

    static void separate(LinearLayout rows) {
        rows.setDividerDrawable(rule(rows));
        rows.setShowDividers(LinearLayout.SHOW_DIVIDER_MIDDLE);
    }

    static void separate(ListView rows, int insetDp) {
        Drawable line=rule(rows);
        int inset=Math.round(rows.getResources().getDisplayMetrics().density*insetDp);
        rows.setDivider(new android.graphics.drawable.InsetDrawable(line,inset,0,inset,0));
        rows.setDividerHeight(line.getIntrinsicHeight());
    }

    public static final class Builder extends AlertDialog.Builder {
        public Builder(Context context){super(context,android.R.style.Theme_Material_Dialog_Alert);}
        @Override public AlertDialog create(){
            AlertDialog dialog=super.create();
            int dp=Math.round(getContext().getResources().getDisplayMetrics().density);
            dialog.getWindow().setBackgroundDrawable(new android.graphics.drawable.InsetDrawable(
                plate(getContext(),PANEL,true), 4*dp));
            dialog.setOnShowListener(ignored->{
                TextView message=dialog.findViewById(android.R.id.message);
                if(message!=null)message.setTextColor(INK);
                for(int id:new int[]{-1,-2,-3}){
                    Button b=dialog.getButton(id);
                    if(b==null)continue;
                    b.setTextColor(new android.content.res.ColorStateList(
                        new int[][]{{-android.R.attr.state_enabled},{}},new int[]{0xffaa9982,GOLD}));
                    b.setBackground(plate(b.getContext(),DARK,false));
                }
                ListView list=dialog.getListView();
                if(list!=null){
                    separate(list,20);
                    list.setSelector(plate(list.getContext(),0xff795226,false));
                }
            });
            return dialog;
        }
    }
}
