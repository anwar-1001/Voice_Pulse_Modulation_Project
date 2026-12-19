package com.anwar.voicepulse.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

@Composable
fun ActionButton(
    label: String,
    modifier: Modifier = Modifier,
    enabled: Boolean = true,
    tint: Color? = null,
    onClick: () -> Unit
) {
    Box(
        modifier
            .height(36.dp)
            .clip(RoundedCornerShape(8.dp))
            .background(Palette.Button)
            .border(1.dp, Palette.Border, RoundedCornerShape(8.dp))
            .clickable(enabled = enabled, onClick = onClick),
        contentAlignment = Alignment.Center
    ) {
        Text(
            label,
            fontSize = 12.sp,
            color = when {
                !enabled -> Palette.Dim.copy(alpha = 0.55f)
                tint != null -> tint
                else -> Palette.Text
            },
            maxLines = 1
        )
    }
}

@Composable
fun SectionLabel(text: String) {
    Text(
        text,
        fontSize = 10.sp,
        color = Palette.Dim,
        modifier = Modifier.padding(top = 10.dp, bottom = 4.dp)
    )
}

@Composable
fun ParamRow(label: String, value: String, enabled: Boolean, onChange: (String) -> Unit) {
    Row(
        Modifier.fillMaxWidth().padding(vertical = 3.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        Text(label, fontSize = 13.sp, color = Palette.Text, modifier = Modifier.weight(1f))
        Box(
            Modifier
                .width(110.dp)
                .height(30.dp)
                .clip(RoundedCornerShape(5.dp))
                .background(Palette.Inset)
                .border(1.dp, Palette.Border, RoundedCornerShape(5.dp))
                .padding(horizontal = 8.dp),
            contentAlignment = Alignment.CenterStart
        ) {
            if (enabled) {
                BasicTextField(
                    value = value,
                    onValueChange = onChange,
                    singleLine = true,
                    textStyle = TextStyle(fontSize = 13.sp, color = Palette.Faint),
                    cursorBrush = SolidColor(Palette.Accent),
                    modifier = Modifier.fillMaxWidth()
                )
            } else {
                Text(value, fontSize = 13.sp, color = Palette.Faint)
            }
        }
    }
}

@Composable
fun InfoRow(label: String, value: String) {
    Row(Modifier.fillMaxWidth().padding(vertical = 3.dp)) {
        Text(label, fontSize = 13.sp, color = Palette.Text, modifier = Modifier.weight(1f))
        Text(value, fontSize = 13.sp, color = Palette.Faint)
    }
}

@Composable
fun NoiseToggle(on: Boolean, onToggle: () -> Unit) {
    Row(verticalAlignment = Alignment.CenterVertically) {
        Text("Noise", fontSize = 13.sp, color = Palette.Text, modifier = Modifier.weight(1f))
        Row(verticalAlignment = Alignment.CenterVertically) {
            Box(
                Modifier
                    .width(46.dp)
                    .height(22.dp)
                    .clip(RoundedCornerShape(11.dp))
                    .background(if (on) Palette.Accent else Palette.Divider)
                    .border(1.dp, if (on) Palette.Accent else Palette.Border, RoundedCornerShape(11.dp))
                    .clickable(onClick = onToggle)
                    .padding(horizontal = 3.dp),
                contentAlignment = if (on) Alignment.CenterEnd else Alignment.CenterStart
            ) {
                Box(Modifier.size(16.dp).clip(CircleShape).background(if (on) Color.White else Palette.Dim))
            }
            Text(
                if (on) "ON" else "OFF",
                fontSize = 11.sp,
                color = if (on) Palette.Accent else Palette.Dim,
                modifier = Modifier.width(34.dp).padding(start = 8.dp),
                textAlign = TextAlign.Start
            )
        }
    }
}

@Composable
fun TechDot(color: Color) {
    Box(Modifier.size(7.dp).clip(CircleShape).background(color))
}
