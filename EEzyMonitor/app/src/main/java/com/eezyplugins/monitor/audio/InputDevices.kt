package com.eezyplugins.monitor.audio

import android.content.Context
import android.media.AudioDeviceCallback
import android.media.AudioDeviceInfo
import android.media.AudioManager
import android.os.Build
import android.os.Handler
import android.os.Looper
import androidx.annotation.RequiresApi
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow

/** An input the user can pick. [id] 0 means "Auto" (best available, follows hot-plug). */
data class InputDevice(val id: Int, val label: String, val kind: Kind, val maxChannels: Int) {
    enum class Kind(val rank: Int) { AUTO(0), BUILTIN(1), WIRED(3), USB(4), BLUETOOTH(2), OTHER(1) }

    companion object {
        val AUTO = InputDevice(0, "Auto (best input)", Kind.AUTO, 2)
    }
}

/**
 * Lists audio inputs (built-in mics, headset/aux jack, USB interfaces) and follows hot-plug.
 * Below Android 6 the system routes the plugged-in headset mic automatically, so only Auto is offered.
 */
class InputDevices(context: Context) {
    private val audioManager = context.getSystemService(Context.AUDIO_SERVICE) as AudioManager
    private val _devices = MutableStateFlow(listOf(InputDevice.AUTO))
    val devices: StateFlow<List<InputDevice>> = _devices

    /** Called on the main thread when an input appears (true) or disappears (false). */
    var onChange: ((InputDevice, Boolean) -> Unit)? = null

    private val callback: Any? = if (Build.VERSION.SDK_INT >= 23) createCallback() else null

    init {
        refresh()
        if (Build.VERSION.SDK_INT >= 23) {
            audioManager.registerAudioDeviceCallback(callback as AudioDeviceCallback, Handler(Looper.getMainLooper()))
        }
    }

    fun release() {
        if (Build.VERSION.SDK_INT >= 23) audioManager.unregisterAudioDeviceCallback(callback as AudioDeviceCallback)
    }

    /** The concrete device Auto would use right now (null = system default). */
    fun bestDevice(): InputDevice? = _devices.value.filter { it.id != 0 }.maxByOrNull { it.kind.rank }

    @RequiresApi(23)
    fun deviceInfo(id: Int): AudioDeviceInfo? =
        audioManager.getDevices(AudioManager.GET_DEVICES_INPUTS).firstOrNull { it.id == id }

    fun refresh() {
        if (Build.VERSION.SDK_INT < 23) return
        val list = mutableListOf(InputDevice.AUTO)
        audioManager.getDevices(AudioManager.GET_DEVICES_INPUTS).forEach { d -> toInput(d)?.let(list::add) }
        _devices.value = list
    }

    @RequiresApi(23)
    private fun createCallback() = object : AudioDeviceCallback() {
        override fun onAudioDevicesAdded(added: Array<out AudioDeviceInfo>) {
            refresh()
            added.filter { it.isSource }.mapNotNull { toInput(it) }.forEach { onChange?.invoke(it, true) }
        }

        override fun onAudioDevicesRemoved(removed: Array<out AudioDeviceInfo>) {
            refresh()
            removed.filter { it.isSource }.mapNotNull { toInput(it) }.forEach { onChange?.invoke(it, false) }
        }
    }

    @RequiresApi(23)
    private fun toInput(d: AudioDeviceInfo): InputDevice? {
        if (!d.isSource) return null
        val kind = when (d.type) {
            AudioDeviceInfo.TYPE_BUILTIN_MIC -> InputDevice.Kind.BUILTIN
            AudioDeviceInfo.TYPE_WIRED_HEADSET, AudioDeviceInfo.TYPE_LINE_ANALOG, AudioDeviceInfo.TYPE_AUX_LINE -> InputDevice.Kind.WIRED
            AudioDeviceInfo.TYPE_USB_DEVICE, AudioDeviceInfo.TYPE_USB_ACCESSORY -> InputDevice.Kind.USB
            AudioDeviceInfo.TYPE_BLUETOOTH_SCO -> InputDevice.Kind.BLUETOOTH
            else -> if (Build.VERSION.SDK_INT >= 26 && d.type == AudioDeviceInfo.TYPE_USB_HEADSET) InputDevice.Kind.USB else return null
        }
        val base = when (kind) {
            InputDevice.Kind.BUILTIN -> builtinLabel(d)
            InputDevice.Kind.WIRED -> when (d.type) {
                AudioDeviceInfo.TYPE_WIRED_HEADSET -> "Headphone jack (headset / aux)"
                else -> "Line input"
            }
            InputDevice.Kind.USB -> "USB: ${d.productName}"
            InputDevice.Kind.BLUETOOTH -> "Bluetooth headset mic (low quality)"
            else -> d.productName.toString()
        }
        val maxCh = d.channelCounts.maxOrNull() ?: d.channelIndexMasks.maxOfOrNull { Integer.bitCount(it) } ?: 2
        return InputDevice(d.id, base, kind, maxCh.coerceAtLeast(1))
    }

    @RequiresApi(23)
    private fun builtinLabel(d: AudioDeviceInfo): String {
        if (Build.VERSION.SDK_INT >= 28) {
            val addr = d.address
            if (addr.contains("back", true)) return "Built-in mic (back)"
            if (addr.contains("top", true)) return "Built-in mic (top)"
            if (addr.contains("bottom", true)) return "Built-in mic (bottom)"
        }
        return "Built-in mic"
    }
}
