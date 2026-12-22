package io.github.aimindseye.sablewatch.wear.ui

import android.bluetooth.BluetoothAdapter
import android.content.ActivityNotFoundException
import android.content.Intent
import android.os.Bundle
import android.provider.Settings
import android.widget.Toast
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.wear.compose.foundation.lazy.ScalingLazyColumn
import androidx.wear.compose.foundation.lazy.rememberScalingLazyListState
import androidx.wear.compose.material3.Button
import androidx.wear.compose.material3.Card
import androidx.wear.compose.material3.FilledTonalButton
import androidx.wear.compose.material3.MaterialTheme
import androidx.wear.compose.material3.ScreenScaffold
import androidx.wear.compose.material3.Text
import androidx.wear.compose.material3.TimeText
import io.github.aimindseye.sablewatch.wear.Permissions
import io.github.aimindseye.sablewatch.wear.R
import io.github.aimindseye.sablewatch.wear.link.BridgeStatus
import io.github.aimindseye.sablewatch.wear.link.LinkState
import io.github.aimindseye.sablewatch.wear.service.SableBridgeService

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent { MaterialTheme { SableWatchScreen() } }
    }
}

private const val DISCOVERABLE_SECONDS = 300

@Composable
fun SableWatchScreen() {
    val context = LocalContext.current
    val listState = rememberScalingLazyListState()
    val status by BridgeStatus.flow.collectAsStateWithLifecycle()
    var allowed by remember { mutableStateOf(Permissions.hasRequired(context)) }

    val askPermissions = rememberLauncherForActivityResult(
        ActivityResultContracts.RequestMultiplePermissions(),
    ) {
        allowed = Permissions.hasRequired(context)
        // Again even if it runs: a sensor permission may be new.
        SableBridgeService.start(context)
    }
    val openScreen = rememberLauncherForActivityResult(ActivityResultContracts.StartActivityForResult()) {}
    val open = { intent: Intent ->
        try {
            openScreen.launch(intent)
        } catch (_: ActivityNotFoundException) {
            Toast.makeText(context, R.string.use_settings, Toast.LENGTH_LONG).show()
        }
    }

    LaunchedEffect(Unit) { SableBridgeService.start(context) }

    ScreenScaffold(scrollState = listState, timeText = { TimeText() }) {
        ScalingLazyColumn(
            modifier = Modifier.fillMaxSize(),
            state = listState,
            contentPadding = PaddingValues(horizontal = 12.dp, vertical = 28.dp),
            verticalArrangement = Arrangement.spacedBy(8.dp),
        ) {
            item {
                Text(
                    text = stringResource(R.string.app_name),
                    style = MaterialTheme.typography.titleMedium,
                    textAlign = TextAlign.Center,
                    modifier = Modifier.fillMaxWidth(),
                )
            }
            if (!allowed) {
                item { Text(stringResource(R.string.why_permissions), textAlign = TextAlign.Center) }
                item {
                    Button(
                        onClick = { askPermissions.launch((Permissions.required + Permissions.optional).toTypedArray()) },
                        modifier = Modifier.fillMaxWidth(),
                    ) { Text(stringResource(R.string.allow)) }
                }
                return@ScalingLazyColumn
            }
            item { LinkCard(R.string.link_classic, status.classic) { SableBridgeService.start(context) } }
            item { LinkCard(R.string.link_ble, status.ble) { SableBridgeService.start(context) } }
            item { LinkCard(R.string.link_wifi, status.wifi) { SableBridgeService.connectWifi(context) } }
            item {
                FilledTonalButton(
                    onClick = {
                        open(
                            Intent(BluetoothAdapter.ACTION_REQUEST_DISCOVERABLE)
                                .putExtra(BluetoothAdapter.EXTRA_DISCOVERABLE_DURATION, DISCOVERABLE_SECONDS),
                        )
                    },
                    modifier = Modifier.fillMaxWidth(),
                ) { Text(stringResource(R.string.make_discoverable)) }
            }
            item {
                FilledTonalButton(
                    onClick = { SableBridgeService.connectWifi(context) },
                    modifier = Modifier.fillMaxWidth(),
                ) { Text(stringResource(R.string.connect_wifi)) }
            }
            item {
                FilledTonalButton(
                    onClick = { open(Intent(Settings.ACTION_BLUETOOTH_SETTINGS)) },
                    modifier = Modifier.fillMaxWidth(),
                ) { Text(stringResource(R.string.bluetooth_settings)) }
            }
            if (Permissions.optional.any { !Permissions.has(context, it) }) {
                item {
                    FilledTonalButton(
                        onClick = { askPermissions.launch(Permissions.optional.toTypedArray()) },
                        modifier = Modifier.fillMaxWidth(),
                    ) { Text(stringResource(R.string.allow_sensors)) }
                }
            }
        }
    }
}

@Composable
private fun LinkCard(name: Int, state: LinkState, onClick: () -> Unit) {
    Card(onClick = onClick, modifier = Modifier.fillMaxWidth()) {
        Text(stringResource(name), style = MaterialTheme.typography.labelLarge)
        Text(
            state.text,
            style = MaterialTheme.typography.bodySmall,
            color = if (state.connected) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.onSurfaceVariant,
        )
    }
}
