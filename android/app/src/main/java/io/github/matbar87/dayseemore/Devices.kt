package io.github.matbar87.dayseemore

import android.annotation.SuppressLint
import android.content.Context
import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import java.io.IOException
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.Inet4Address
import java.net.InetAddress
import java.net.InetSocketAddress
import java.net.Socket
import java.net.SocketTimeoutException
import java.util.concurrent.Executors
import java.util.concurrent.TimeUnit

/** Urządzenia znane aplikacji i to, które jest na pulpicie. */
class Devices private constructor(private val app: Context) {
    private val prefs = app.getSharedPreferences("devices", Context.MODE_PRIVATE)
    private val open = HashMap<String, Device>()

    private var ids: List<String>
        get() = prefs.getString("ids", "")!!.split(',').filter { it.isNotEmpty() }
        set(v) = prefs.edit().putString("ids", v.joinToString(",")).apply()

    val all: List<Device> get() = ids.map { get(it) }

    @Synchronized fun get(id: String): Device = open.getOrPut(id) { Device(app, id) }

    /** Wybrane urządzenie; gdy żadnego nie ma, puste, które na każde polecenie odpowiada prośbą o wybór. */
    var current: Device
        get() = get(prefs.getString("current", "")!!.ifEmpty { ids.firstOrNull().orEmpty() })
        set(d) = prefs.edit().putString("current", d.id).apply()

    @Synchronized fun add(id: String): Device {
        if (id !in ids) ids = ids + id
        return get(id)
    }

    @Synchronized fun remove(d: Device) {
        ids = ids - d.id
        if (prefs.getString("current", "") == d.id) prefs.edit().remove("current").apply()
        open.remove(d.id)
        app.deleteSharedPreferences("device_${d.id}")
    }

    companion object {
        @SuppressLint("StaticFieldLeak")  // trzyma kontekst aplikacji, nie ekranu
        @Volatile private var one: Devices? = null
        fun of(c: Context): Devices = one ?: synchronized(this) { one ?: Devices(c.applicationContext).also { one = it } }
    }
}

/** Szukanie urządzeń w sieci domowej. Wywoływać poza wątkiem głównym. */
object Search {
    private const val THREADS = 40

    /** Sieć domowa: Wi-Fi albo kabel. null = telefon ma tylko dane komórkowe (albo sam jest hotspotem). */
    @Suppress("DEPRECATION")  // allNetworks: potrzebny jednorazowy stan, nie nasłuch
    fun homeNetwork(c: Context): Network? {
        val cm = c.getSystemService(ConnectivityManager::class.java)
        return cm.allNetworks.firstOrNull { n ->
            val caps = cm.getNetworkCapabilities(n) ?: return@firstOrNull false
            (caps.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) || caps.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET)) &&
                !caps.hasTransport(NetworkCapabilities.TRANSPORT_VPN)
        }
    }

    /** Wszystkie adresy sieci, w której jest telefon. */
    fun addresses(c: Context, net: Network): List<String> {
        val lp = c.getSystemService(ConnectivityManager::class.java).getLinkProperties(net) ?: return emptyList()
        return lp.linkAddresses.filter { it.address is Inet4Address }.flatMap { Proto.neighbours(it.address.hostAddress.orEmpty(), it.prefixLength) }.distinct()
    }

    /** Sprawdza adresy równolegle; [found] wywoływane w tle dla każdego rozpoznanego urządzenia. Wraca po sprawdzeniu wszystkich. */
    fun scan(net: Network?, addresses: List<String>, port: Int = 80, found: (Found) -> Unit) {
        val pool = Executors.newFixedThreadPool(THREADS)
        val link = Device.link(net)
        for (a in addresses) pool.execute {
            if (isOpen(net, a, port)) link.identify(if (port == 80) a else "$a:$port")?.let(found)
        }
        pool.shutdown()
        pool.awaitTermination(90, TimeUnit.SECONDS)
    }

    private fun isOpen(net: Network?, address: String, port: Int) = try {
        (net?.socketFactory?.createSocket() ?: Socket()).use { it.connect(InetSocketAddress(address, port), 900); true }
    } catch (e: IOException) { false }

    /** Adresy IPv4 dla adresu albo nazwy. Dwa urządzenia z tą samą nazwą dają dwa adresy. */
    fun resolve(net: Network?, host: String): List<String> {
        if (host.none { it.isLetter() }) return listOf(host)
        val local = if (host.endsWith(".local", true)) askMdns(net, host) else emptyList()
        if (local.isNotEmpty()) return local
        return try {
            (net?.getAllByName(host) ?: InetAddress.getAllByName(host)).filterIsInstance<Inet4Address>().mapNotNull { it.hostAddress }
        } catch (e: IOException) { emptyList() }
    }

    private fun askMdns(net: Network?, name: String): List<String> {
        val out = LinkedHashSet<String>()
        try {
            DatagramSocket().use { s ->
                net?.bindSocket(s)
                val q = Proto.mdnsQuery(name)
                val buf = ByteArray(1500)
                val group = InetAddress.getByAddress(byteArrayOf(224.toByte(), 0, 0, 251.toByte()))
                for (i in 0 until 3) {
                    s.send(DatagramPacket(q, q.size, group, 5353))
                    val until = System.currentTimeMillis() + 600
                    while (true) {
                        val left = until - System.currentTimeMillis()
                        if (left <= 0) break
                        s.soTimeout = left.toInt()
                        val p = DatagramPacket(buf, buf.size)
                        try { s.receive(p) } catch (e: SocketTimeoutException) { break }
                        Proto.mdnsAddress(buf, p.length, name)?.let(out::add)
                    }
                    if (out.isNotEmpty()) break
                }
            }
        } catch (e: IOException) { /* bez mDNS zostaje zwykły DNS */ } catch (e: IllegalArgumentException) { /* nazwa nie nadaje się do mDNS */ }
        return out.toList()
    }
}
