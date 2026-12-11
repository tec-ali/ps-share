package com.psshare.mirror

import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow

enum class MirrorPhase { IDLE, CONNECTING, LIVE, ERROR }

data class MirrorStatus(
    val phase: MirrorPhase = MirrorPhase.IDLE,
    val detail: String = "",
    val fps: Double = 0.0,
    val width: Int = 0,
    val height: Int = 0,
)

/** Status des Spiegel-Dienstes fuer die Oberflaeche. */
object MirrorState {
    private val _status = MutableStateFlow(MirrorStatus())
    val status: StateFlow<MirrorStatus> = _status

    fun set(status: MirrorStatus) {
        _status.value = status
    }

    fun update(block: (MirrorStatus) -> MirrorStatus) {
        _status.value = block(_status.value)
    }
}
