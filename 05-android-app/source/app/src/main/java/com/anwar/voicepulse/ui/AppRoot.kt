package com.anwar.voicepulse.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import com.anwar.voicepulse.VoicePulseState

@Composable
fun AppRoot(state: VoicePulseState, onLoadFile: () -> Unit, onRecord: () -> Unit) {
    BoxWithConstraints(Modifier.fillMaxSize().background(Palette.Bg)) {
        val wide = maxWidth >= 700.dp
        if (wide) {
            Column(Modifier.fillMaxSize()) {
                Row(Modifier.weight(1f).fillMaxWidth()) {
                    Column(
                        Modifier
                            .width(350.dp)
                            .fillMaxHeight()
                            .verticalScroll(rememberScrollState())
                            .padding(12.dp)
                    ) {
                        TabBar(state, vertical = true)
                        Spacer(Modifier.height(12.dp))
                        FileRow(state, onLoadFile, onRecord)
                        Spacer(Modifier.height(12.dp))
                        ParametersCard(state)
                    }
                    Box(Modifier.width(1.dp).fillMaxHeight().background(Palette.Divider))
                    Column(
                        Modifier
                            .weight(1f)
                            .fillMaxHeight()
                            .verticalScroll(rememberScrollState())
                            .padding(12.dp)
                    ) {
                        ButtonsCard(state)
                        Spacer(Modifier.height(12.dp))
                        Content(state, wide = true)
                    }
                }
                StatusBanner(state)
            }
        } else {
            Column(Modifier.fillMaxSize()) {
                TabBar(state)
                Column(
                    Modifier
                        .weight(1f)
                        .fillMaxWidth()
                        .verticalScroll(rememberScrollState())
                        .padding(horizontal = 10.dp)
                ) {
                    FileRow(state, onLoadFile, onRecord)
                    Spacer(Modifier.height(12.dp))
                    ParametersCard(state)
                    Spacer(Modifier.height(12.dp))
                    Content(state, wide = false)
                    Spacer(Modifier.height(10.dp))
                }
                StatusBanner(state)
                Box(Modifier.padding(horizontal = 10.dp, vertical = 6.dp)) {
                    ButtonsCard(state)
                }
            }
        }
    }
}

@Composable
private fun Content(state: VoicePulseState, wide: Boolean) {
    when (state.tab) {
        0 -> SignalScreen(state, wide)
        in 1..5 -> TechniqueScreen(state, state.tab - 1, wide)
        else -> ComparisonScreen(state, wide)
    }
}
