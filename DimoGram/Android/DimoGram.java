package org.dimobox.dimogram;
import android.app.*;
import android.content.*;
import android.graphics.*;
import android.net.Uri;
import android.os.*;
import java.lang.Process;
import android.provider.MediaStore;
import android.text.*;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.util.concurrent.*;
import org.json.*;

public final class DimoGram extends Activity {
 LinearLayout body; TextView status; EditText phone,api,hash,input; ListView list;
 Process child; BufferedWriter pipe; boolean busy,closed,channel; int current=-1,opening=-1;
 String recipient="",pending="",stage="login"; JSONArray media;
 File camera; String sourceType; AlertDialog dialog;
 final ExecutorService worker=Executors.newSingleThreadExecutor();
 int dp(int n){return Math.round(getResources().getDisplayMetrics().density*n);}
 void add(View v,int size){body.addView(v,new LinearLayout.LayoutParams(-1,size==0?0:size==1?-2:dp(size),size==0?1:0));}
 TextView label(String t,int size){TextView v=new TextView(this);v.setText(t);v.setTextSize(size);v.setTextColor(0xff183c54);v.setPadding(dp(13),dp(8),dp(13),dp(8));return v;}
 void screen(String t,boolean scroll){
  stage=t;LinearLayout frame=new LinearLayout(this);frame.setOrientation(1);frame.setBackgroundColor(0xffeff5fa);
  TextView title=label(t,19);title.setBackgroundColor(0xff246994);title.setTextColor(Color.WHITE);title.setSingleLine();frame.addView(title);
  status=label("",14);status.setVisibility(8);frame.addView(status);
  body=new LinearLayout(this);body.setOrientation(1);body.setPadding(dp(7),dp(4),dp(7),dp(4));
  if(scroll){ScrollView sc=new ScrollView(this);sc.addView(body);frame.addView(sc,new LinearLayout.LayoutParams(-1,0,1));}else frame.addView(body,new LinearLayout.LayoutParams(-1,0,1));
  setContentView(frame);
 }
 EditText field(String s,int type){EditText e=new EditText(this);e.setHint(s);e.setSingleLine();e.setInputType(type);e.setSaveEnabled(false);add(e,1);return e;}
 Button btn(String t,final String k){Button b=new Button(this);b.setText(t);b.setTextSize(15);b.setOnClickListener(new View.OnClickListener(){public void onClick(View v){if(!busy||k.equals("exit"))action(k);}});return b;}
 void bar(String... a){LinearLayout row=new LinearLayout(this);for(int i=0;i<a.length;i+=2)row.addView(btn(a[i],a[i+1]),new LinearLayout.LayoutParams(0,-2,1));add(row,1);}
 void note(String s){status.setVisibility(s.length()==0?8:0);status.setText(s);}
 public void onCreate(Bundle b){super.onCreate(b);getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
  File[] files=getCacheDir().listFiles();if(files!=null)for(File f:files)if(f.getName().matches("(upload-|camera-|view-).*|received.dat"))f.delete();login();
 }
 void login(){
  stop();current=-1;busy=false;screen("DimoGram",true);add(label("Вход в Telegram",23),1);
  add(label("Неофициальный клиент. Используйте API ID и API hash своего приложения с my.telegram.org. Сеанс действует до закрытия.",15),1);
  api=field("API ID",2);hash=field("API hash",129);phone=field("Телефон с кодом страны",3);
  bar("Получить код","login");bar("Войти по QR-коду","qr");
 }
 void stop(){final Process p=child;child=null;if(p!=null){try{p.getOutputStream().close();}catch(Exception ignored){}new Thread(new Runnable(){public void run(){SystemClock.sleep(4500);p.destroy();}}).start();}}
 public void onDestroy(){closed=true;stop();worker.shutdownNow();super.onDestroy();}
 void start(final JSONObject login)throws Exception{
  String path=getApplicationInfo().nativeLibraryDir+"/libdimogram.so";
  final Process p=new ProcessBuilder(path).directory(getCacheDir()).start();child=p;
  pipe=new BufferedWriter(new OutputStreamWriter(p.getOutputStream(),"UTF-8"));
  new Thread(new Runnable(){public void run(){
   try{BufferedReader in=new BufferedReader(new InputStreamReader(p.getInputStream(),"UTF-8"));
    for(String line;(line=in.readLine())!=null;){final JSONObject e=new JSONObject(line);runOnUiThread(new Runnable(){public void run(){if(!closed&&child==p)handle(e);}});}
   }catch(Exception ignored){}
   runOnUiThread(new Runnable(){public void run(){if(!closed&&child==p){login();note("Соединение завершено. Проверьте совместимость устройства и доступ к сети.");}}});
  }}).start();write(login);
 }
 void write(final JSONObject q){
  busy=true;note("Подключение…");final BufferedWriter w=pipe;final Process target=child;
  worker.execute(new Runnable(){public void run(){try{w.write(q.toString());w.newLine();w.flush();}
   catch(Exception e){runOnUiThread(new Runnable(){public void run(){if(child==target&&!closed){login();note("Ошибка подключения");}}});}}});
 }
 void send(String k,int i,String s){try{write(new JSONObject().put("Kind",k).put("Index",i).put("Text",s));}catch(Exception e){busy=false;note("Ошибка запроса");}}
 void ask(String msg,final Runnable ok){new AlertDialog.Builder(this).setMessage(msg).setNegativeButton("Отмена",null).setPositiveButton("Да",new DialogInterface.OnClickListener(){public void onClick(DialogInterface d,int w){ok.run();}}).show();}
 void menu(final String[] names,final String[] keys){new AlertDialog.Builder(this).setItems(names,new DialogInterface.OnClickListener(){public void onClick(DialogInterface d,int i){action(keys[i]);}}).show();}
 void action(final String k){
  try{
   if(k.equals("exit")){login();return;}
   if(k.equals("login")||k.equals("qr")){
    String num=k.equals("qr")?"":phone.getText().toString().trim();String id=api.getText().toString().trim(),h=hash.getText().toString().trim();
    if(!h.matches("(?i)[0-9a-f]{32}")||!id.matches("[1-9][0-9]{0,8}")||k.equals("login")&&!num.matches("[+][0-9]{6,15}")){note("Проверьте API ID, API hash и номер телефона.");return;}
    start(new JSONObject().put("Kind","login").put("ID",Integer.parseInt(id)).put("Hash",h).put("Text",num));hash.setText("");phone.setText("");return;
   }
   if(k.equals("code")||k.equals("password")){if(input.length()>0){send(k,0,input.getText().toString());input.setText("");}return;}
   if(k.equals("list")){send(k,0,"");return;}
   if(k.equals("read")){opening=current;send(k,current,"");return;}
   if(k.equals("send")){if(input.length()>0){pending="send";send(k,0,input.getText().toString());}return;}
   if(k.equals("chat")){
    if(channel)menu(new String[]{"О чате и участниках","История аватарок","Подписаться или вступить","Отписаться или выйти"},new String[]{"about","album","join","leave"});
    else menu(new String[]{"О чате, участниках и командах бота","История аватарок"},new String[]{"about","album"});return;
   }
   if(k.equals("join")||k.equals("leave")){
    ask(k.equals("join")?"Вступить или подписаться на «"+recipient+"»?":"Выйти из «"+recipient+"»? Доступ к закрытому чату может быть потерян.",new Runnable(){public void run(){send(k,0,"");}});return;
   }
   if(k.equals("more")){menu(new String[]{"Информация о чате","Сделать фото","Снять видео","Кружок из квадратного MP4","Фото из галереи","Выбрать файл","Вложения чата","Стикеры","Избранные стикеры","Эмодзи Premium","Профиль"},new String[]{"chat","camera","circle","square","photo","file","files","stickers","fav","custom","account"});return;}
   if(k.equals("link")){
    final EditText url=new EditText(this);url.setHint("@имя, t.me/имя, t.me/nft/…");url.setSingleLine();
    new AlertDialog.Builder(this).setTitle("Открыть ссылку").setView(url).setNegativeButton("Отмена",null).setPositiveButton("Открыть",new DialogInterface.OnClickListener(){public void onClick(DialogInterface d,int w){send("link",0,url.getText().toString());}}).show();return;
   }
   if(k.equals("circle")){sourceType=k;startActivityForResult(new Intent(MediaStore.ACTION_VIDEO_CAPTURE).putExtra(MediaStore.EXTRA_DURATION_LIMIT,60),2);return;}
   if(k.equals("square")){sourceType=k;startActivityForResult(new Intent(Intent.ACTION_GET_CONTENT).addCategory(Intent.CATEGORY_OPENABLE).setType("video/mp4"),2);return;}
   if(k.equals("account")){menu(new String[]{"Подарки","Установить эмодзи-статус","Убрать статус","Выйти"},new String[]{"gifts","status","clearStatus","logout"});return;}
   if(k.equals("logout")){ask("Завершить сеанс на этом устройстве?",new Runnable(){public void run(){login();}});return;}
   if(k.equals("clearStatus")){ask("Убрать статус?",new Runnable(){public void run(){send("clearStatus",0,"");}});return;}
   if(k.equals("camera")){
    camera=File.createTempFile("camera-",".jpg",getCacheDir());
    Uri u=MediaFiles.uri(camera.getName());Intent i=new Intent(MediaStore.ACTION_IMAGE_CAPTURE);i.putExtra(MediaStore.EXTRA_OUTPUT,u);i.addFlags(3);
    for(android.content.pm.ResolveInfo ri:getPackageManager().queryIntentActivities(i,0))grantUriPermission(ri.activityInfo.packageName,u,3);
    startActivityForResult(i,1);return;
   }
   if(k.equals("photo")||k.equals("file")){sourceType=k;startActivityForResult(new Intent(Intent.ACTION_GET_CONTENT).addCategory(Intent.CATEGORY_OPENABLE).setType(k.equals("photo")?"image/*":"*/*"),2);return;}
   if(k.equals("files")){choices(media,"open",null);return;}
   pending=k;send(k,0,"");
  }catch(Exception ex){busy=false;note("Компонент недоступен. Проверьте приложение камеры, файловый менеджер и поддержку системы.");}
 }
 void choices(final JSONArray a,final String k,final JSONArray data){
  if(a==null||a.length()==0){note("Список пуст");return;}
  final String[] items=new String[a.length()];for(int i=0;i<items.length;i++)items[i]=a.optString(i);
  new AlertDialog.Builder(this).setItems(items,new DialogInterface.OnClickListener(){public void onClick(DialogInterface d,final int i){
   if(k.equals("open")||k.equals("photoPlay")){send(k,i,"");return;}
   ask((k.equals("statusPick")?"Установить статус":"Отправить в «"+recipient+"»")+" — "+items[i]+"?",new Runnable(){public void run(){send(k,i,data==null?"":data.optString(i));}});
  }}).show();
 }

 void handle(JSONObject e){
  String k=e.optString("Kind"),s=e.optString("Text");JSONArray a=e.optJSONArray("Items"),data=e.optJSONArray("Data");busy=false;note("");
  if(k.equals("fail")){login();note(s);return;}
  if(k.equals("error")||k.equals("info")){if(current<0&&!stage.equals("Чаты")){screen("Чаты",true);bar("Обновить","list","Выйти","logout");}addInfo(s);return;}
  if(k.equals("qr")){
   screen("Вход по QR-коду",true);
   int n=a.length();Bitmap b=Bitmap.createBitmap((n+8)*6,(n+8)*6,Bitmap.Config.RGB_565);Canvas c=new Canvas(b);c.drawColor(Color.WHITE);Paint p=new Paint();p.setColor(Color.BLACK);
   for(int y=0;y<n;y++)for(int x=0;x<n;x++)if(a.optString(y).charAt(x)=='1')c.drawRect(24+x*6,24+y*6,30+x*6,30+y*6,p);
   final ImageView img=new ImageView(this);img.setImageBitmap(b);add(img,245);
   img.postDelayed(new Runnable(){public void run(){img.setImageDrawable(null);}},Math.max(1,e.optLong("Until")*1000L-System.currentTimeMillis()));
   add(label("На другом устройстве откройте Telegram → Настройки → Устройства → Подключить устройство.",16),1);bar("Отмена","exit");return;
  }
  if(k.equals("code")||k.equals("password")){
   screen("Вход в Telegram",true);add(label(s,18),1);input=field(k.equals("password")?"Облачный пароль":"Код",k.equals("password")?129:2);bar("Войти",k,"Отмена","exit");return;
  }
  if(k.equals("album")){choices(a,"photoPlay",null);return;}
  if(k.equals("pick")){choices(a,pending.equals("status")?"statusPick":"pick",null);return;}
  if(k.equals("react")){choices(a,"react",data);return;}
  if(k.equals("received")){viewFile(s);return;}
  final boolean chats=k.equals("list");
  String draft=(!chats&&current>=0&&input!=null&&!pending.equals("send"))?input.getText().toString():"";pending="";
  if(chats){current=-1;screen("Чаты",false);bar("Обновить","list","Ссылка","link","Профиль","account");}
  else {channel=e.optBoolean("Channel");current=e.optJSONArray("IDs").optInt(0,opening);opening=current;recipient=s;media=data;screen(s,false);bar("К чатам","list","Обновить","read","＋ Меню","more");}
  list=new ListView(this);add(list,0);
  final String[] lines=new String[a==null?0:a.length()];for(int i=0;i<lines.length;i++)lines[i]=a.optString(i);
  if(lines.length==0)note(chats?"Нет чатов":"Нет сообщений");
  list.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_list_item_1,lines){
   public View getView(int i,View v,ViewGroup parent){TextView row=label(lines[i],16);row.setBackgroundColor(lines[i].startsWith("Вы  ")?0xffd5efff:Color.WHITE);return row;}
  });
  list.setOnItemClickListener(new AdapterView.OnItemClickListener(){public void onItemClick(AdapterView<?> v,View w,int i,long l){if(!busy){if(chats)opening=i;send(chats?"read":"reactions",i,"");}}});
  if(!chats){list.setSelection(Math.max(0,lines.length-1));input=field("Сообщение",1);input.setText(draft);bar("Камера","camera","Файл","file","Отправить","send");}
 }
 void addInfo(String s){new AlertDialog.Builder(this).setMessage(s).setPositiveButton("ОК",null).show();}
 void viewFile(String type){
  File src=new File(getCacheDir(),"received.dat");
  if(type.equals("image")){
   BitmapFactory.Options o=new BitmapFactory.Options();o.inJustDecodeBounds=true;BitmapFactory.decodeFile(src.getPath(),o);o.inJustDecodeBounds=false;o.inSampleSize=1;while(Math.max(o.outWidth,o.outHeight)/o.inSampleSize>1024)o.inSampleSize*=2;
   Bitmap img=BitmapFactory.decodeFile(src.getPath(),o);if(img!=null){ImageView v=new ImageView(this);v.setImageBitmap(img);new AlertDialog.Builder(this).setView(v).setPositiveButton("ОК",null).show();src.delete();return;}
  }
  final File dst=new File(getCacheDir(),"view-"+System.currentTimeMillis()+".dat");
  if(!src.renameTo(dst)){note("Невозможно открыть файл");return;}
  if(type.equals("video")){
   final VideoView v=new VideoView(this);v.setVideoURI(MediaFiles.uri(dst.getName()));
   v.setOnPreparedListener(new android.media.MediaPlayer.OnPreparedListener(){public void onPrepared(android.media.MediaPlayer p){p.setLooping(true);v.start();}});
   new AlertDialog.Builder(this).setView(v).setPositiveButton("Закрыть",null).setOnDismissListener(new DialogInterface.OnDismissListener(){public void onDismiss(DialogInterface d){v.stopPlayback();dst.delete();}}).show();return;
  }
  final String mime=type.equals("audio")?"audio/*":type.equals("video")?"video/*":"application/octet-stream";
  ask("Передать файл выбранному приложению для просмотра?",new Runnable(){public void run(){try{startActivity(Intent.createChooser(new Intent(Intent.ACTION_VIEW).setDataAndType(MediaFiles.uri(dst.getName()),mime).addFlags(1),"Открыть файл"));}catch(Exception e){note("Нет подходящего приложения");}}});
 }
 protected void onActivityResult(int request,int result,Intent intent){
  if(request==1&&camera!=null)revokeUriPermission(MediaFiles.uri(camera.getName()),3);
  if(result!=RESULT_OK||current<0){if(camera!=null)camera.delete();return;}
  final File photo=request==1?camera:null;final Uri u=intent==null?null:intent.getData();
  if(photo==null&&(u==null||!"content".equals(u.getScheme())||"org.dimobox.dimogram.files".equals(u.getAuthority()))){note("Выберите файл через системное меню");return;}
  final int target=current;busy=true;note("Чтение файла…");
  worker.execute(new Runnable(){public void run(){
   File f=null;
   try{
    String mime=photo!=null?"image/jpeg":getContentResolver().getType(u);
    String ext="image/jpeg".equals(mime)?".jpg":"image/png".equals(mime)?".png":"video/mp4".equals(mime)?".mp4":"application/pdf".equals(mime)?".pdf":".bin";
    f=File.createTempFile("upload-",ext,getCacheDir());
    InputStream in=photo!=null?new FileInputStream(photo):getContentResolver().openInputStream(u);
    try{FileOutputStream os=new FileOutputStream(f);try{byte[] buf=new byte[32768];long n=0;int len;
     while((len=in.read(buf))!=-1){n+=len;if(n>67108864)throw new IOException();os.write(buf,0,len);}if(n==0)throw new IOException();
    }finally{os.close();}}finally{in.close();}
    final File upload=f;
    int side=0,sec=0;
    if(photo==null&&("square".equals(sourceType)||"circle".equals(sourceType))&&ext.equals(".mp4")&&Build.VERSION.SDK_INT>=14){
     android.media.MediaMetadataRetriever m=new android.media.MediaMetadataRetriever();
     try{m.setDataSource(upload.getPath());int w=Integer.parseInt(m.extractMetadata(18)),h=Integer.parseInt(m.extractMetadata(19));int ms=Integer.parseInt(m.extractMetadata(9));
      if(w==h&&w>0&&w<=640&&ms>0&&ms<=60000){side=w;sec=(ms+999)/1000;}
     }catch(Exception ignored){}finally{m.release();}
    }
    final int size=side,duration=sec;
    runOnUiThread(new Runnable(){public void run(){
     busy=false;if(closed||target!=current){upload.delete();return;}note("");
     new AlertDialog.Builder(DimoGram.this).setMessage((size>0?"Отправить кружок ":"Отправить файл ")+(upload.length()/1024)+" КБ в «"+recipient+"»?").setPositiveButton("Отправить",new DialogInterface.OnClickListener(){public void onClick(DialogInterface d,int w){send(size>0?"round":"file",duration*1000+size,upload.getName());}}).setNegativeButton("Отмена",new DialogInterface.OnClickListener(){public void onClick(DialogInterface d,int w){upload.delete();}}).setOnCancelListener(new DialogInterface.OnCancelListener(){public void onCancel(DialogInterface d){upload.delete();}}).show();
    }});
   }catch(Exception e){if(f!=null)f.delete();runOnUiThread(new Runnable(){public void run(){busy=false;note("Файл пуст, недоступен или больше 64 МБ.");}});}
   finally{if(photo!=null)photo.delete();}
  }});
 }
 public void onBackPressed(){if(child==null){finish();return;}if(current>=0&&!busy){send("list",0,"");return;}action("logout");}
}
