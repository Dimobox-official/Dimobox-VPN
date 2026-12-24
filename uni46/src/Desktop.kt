package com.openrad.mobile.engine
import java.awt.*
import java.awt.event.*
import java.io.*
import java.nio.file.Files
import java.nio.file.StandardCopyOption.*
import javax.swing.*
import kotlin.concurrent.thread
import kotlin.system.exitProcess

private fun helper(cmd:String)=ProcessBuilder(File("RadTap.exe").absolutePath,cmd).start()
private fun protect(cmd:String,bytes:ByteArray):ByteArray {
 val p=helper(cmd)
 try{
 p.outputStream.use{it.write(bytes)}
 val result=p.inputStream.use{it.readBytes()}
 check(p.waitFor()==0 && result.isNotEmpty())
 return result
 }finally{bytes.fill(0);p.destroy()}
}
private class Vault(val file:File):IdentityStore{
 override fun load():Identity?{
 if(!file.exists())return null
 require(file.length() in 1..65536L)
 val plain=protect("open",file.readBytes())
 try{
 val d=DataInputStream(plain.inputStream())
 if(d.readByte().toInt()==0)throw RegistrationPendingException()
 return Identity(d.readLong(),d.readInt(),d.readUTF(),ByteArray(16).also{d.readFully(it)},ByteArray(d.readUnsignedShort()).also{d.readFully(it)},d.readUTF())
 }finally{plain.fill(0)}
 }
 private fun commit(data:ByteArray){
 file.parentFile.mkdirs()
 val tmp=File.createTempFile("rad",".tmp",file.parentFile)
 try{
 val sealed=protect("seal",data)
 FileOutputStream(tmp).use{it.write(sealed);it.fd.sync()}
 Files.move(tmp.toPath(),file.toPath(),ATOMIC_MOVE,REPLACE_EXISTING)
 }finally{tmp.delete()}
 }
 override fun save(identity:Identity){
 val data=ByteArrayOutputStream()
 DataOutputStream(data).use{d->with(identity){
 d.writeByte(1);d.writeLong(rid);d.writeInt(vip);d.writeUTF(nodeName);d.write(address)
 d.writeShort(credential.size);d.write(credential);d.writeUTF(serverAddress)
 }}
 commit(data.toByteArray())
 }
 override fun markRegistrationPending(){check(!file.exists());commit(byteArrayOf(0))}
 override fun clear(){Files.deleteIfExists(file.toPath())}
}
private class RadWindow:EngineListener{
 val win=JFrame("Dimobox  /  OpenRad для сетей Radmin VPN")
 val status=JLabel("Готов к запуску. Нужен свободный TAP Dimobox с DHCP.")
 val network=JTextField(17)
 val password=JPasswordField(14)
 val start=JButton("Подключиться")
 val join=JButton("Войти в сеть")
 val output=JTextArea(10,45)
 val appdir=File(requireNotNull(System.getenv("APPDATA")),"Dimobox/OpenRad")
 val vault=Vault(File(appdir,"identity.bin"))
 val engine=Engine(EngineConfig(nodeName="Dimobox-PC"),vault,this)
 @Volatile var tap:Process?=null
 @Volatile var ready=false
 @Volatile var closing=false
 var started=false
 var attempted=false
 init{
 val controls=JPanel(FlowLayout(FlowLayout.LEFT))
 controls.add(JLabel("Сеть"));controls.add(network);controls.add(JLabel("Пароль"));controls.add(password)
 val buttons=JPanel(FlowLayout(FlowLayout.LEFT));buttons.add(start);buttons.add(join)
 val stop=JButton("Отключить и выйти");buttons.add(stop)
 val header=JPanel(GridLayout(3,1));header.add(controls);header.add(buttons);header.add(status)
 val root=JPanel(BorderLayout(8,8));root.border=BorderFactory.createEmptyBorder(10,12,12,12)
 root.add(header,BorderLayout.NORTH);output.isEditable=false;output.lineWrap=true
 output.text="Неофициальный клиент OpenRad. Вход в существующую сеть по имени и паролю. При первом подключении будет зарегистрирован узел. Его данные защищены Windows DPAPI. Пароль сети не сохраняется."
 root.add(JScrollPane(output));win.contentPane=root
 win.defaultCloseOperation=WindowConstants.DO_NOTHING_ON_CLOSE
 win.addWindowListener(object:WindowAdapter(){override fun windowClosing(e:WindowEvent){shutdown()}})
 start.addActionListener{
 if(!started&&JOptionPane.showConfirmDialog(win,"Подключить этот компьютер к сервису через OpenRad? При первом запуске будет создан узел Dimobox-PC и открыт адаптер Dimobox для сети 26.0.0.0/8.","OpenRad",JOptionPane.YES_NO_OPTION)==JOptionPane.YES_OPTION){
 started=true;start.isEnabled=false;engine.start()
 }}
 stop.addActionListener{shutdown()}
 join.isEnabled=false
 join.addActionListener{
 val name=network.text.trim()
 if(name.isEmpty())return@addActionListener
 val pw=password.password;password.text="";join.isEnabled=false
 engine.join(name,pw.takeIf{it.isNotEmpty()}){r->
 pw.fill('\u0000')
 val result=when(r){
 is CommandResult.Failed->"Запрос не выполнен. Проверьте сеть и пароль."
 is CommandResult.Network->if((r.outcome as? NetworkOperation.Outcome.Joined)?.pendingApproval==true)"Ожидание подтверждения владельца." else "Запрос обработан. Проверьте список сетей."
 else->"Проверьте список сетей."}
 SwingUtilities.invokeLater{JOptionPane.showMessageDialog(win,result)}
 }}
 win.pack();win.setLocationRelativeTo(null)
 }
 fun shutdown(){
 if(closing)return
 closing=true;win.isEnabled=false;status.text="Завершение подключения…"
 thread{try{tap?.destroy();engine.stop()}finally{exitProcess(0)}}
 }
 private fun attach(vip:Int){
 attempted=true
 thread(isDaemon=true){
 try{
 val p=helper(Ip.format(vip));tap=p
 val input=DataInputStream(p.inputStream)
 check(input.readUnsignedShort()==0)
 engine.tunAttached=true;ready=true
 while(!closing){val n=input.readUnsignedShort();require(n in 20..1500)
 val packet=ByteArray(n);input.readFully(packet);engine.sendIp(packet,n)}
 }catch(e:Exception){}finally{engine.tunAttached=false;ready=false;tap?.destroy()
 if(!closing)SwingUtilities.invokeLater{JOptionPane.showMessageDialog(win,"Не удалось открыть TAP Dimobox или адаптер отключился. Проверьте имя, DHCP и права доступа. Затем перезапустите OpenRad.")}}
 }
 }
 @Synchronized override fun onPacket(packet:ByteArray){
 if(!ready||packet.size !in 20..1500)return
 try{val o=tap?.outputStream?:return;o.write(packet.size shr 8);o.write(packet.size);o.write(packet);o.flush()}catch(e:IOException){tap?.destroy()}
 }
 override fun onState(state:EngineState){
 SwingUtilities.invokeLater{
 if(closing)return@invokeLater
 val online=state.phase==EngineState.Phase.ONLINE
 if(online&&!attempted&&state.vip!=null)attach(state.vip)
 join.isEnabled=online&&ready
 status.text=state.phase.name+"   "+(state.vip?.let{Ip.format(it)}?:"")+"   TAP "+(if(ready)"включён" else "ожидание")
 output.text=buildString{
 state.error?.let{appendLine(it.take(160))}
 appendLine("Сети")
 state.networks.forEach{appendLine(it.name+"    "+it.memberCount)}
 appendLine("\nУчастники")
 state.peers.forEach{appendLine(Ip.format(it.vip)+"    "+it.name+"    "+it.link)}
 }
 }
 }
}
fun main(args:Array<String>){
 if(args.firstOrNull()=="--test"){
 val b=ByteArray(32){it.toByte()}
 check(protect("open",protect("seal",b.clone())).contentEquals(b))
 println("OpenRad DPAPI OK")
 val win=RadWindow()
 check(win.engine.snapshot().phase==EngineState.Phase.STOPPED)
 println("OpenRad engine and UI OK")
 win.win.dispose();exitProcess(0)
 }
 SwingUtilities.invokeLater{try{RadWindow().win.isVisible=true}catch(e:Throwable){JOptionPane.showMessageDialog(null,e.javaClass.name)}}
}

