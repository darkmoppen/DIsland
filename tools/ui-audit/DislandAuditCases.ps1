function Sample-AuditProcess([string]$Name) {
    $script:process.Refresh()
    $before=$script:process.TotalProcessorTime.TotalMilliseconds
    $clock=[Diagnostics.Stopwatch]::StartNew()
    Start-Sleep -Milliseconds 3000
    $script:process.Refresh()
    $manifest.processMetrics += [pscustomobject]@{
        state=$Name;seconds=[Math]::Round($clock.Elapsed.TotalSeconds,2)
        cpuMilliseconds=[Math]::Round($script:process.TotalProcessorTime.TotalMilliseconds-$before,1)
        workingSetMiB=[Math]::Round($script:process.WorkingSet64/1MB,1)
    }
}

function Click-WidgetLabel([int]$Widget,[string]$Text) {
    # Only call this with known labels on the synthetic Focus or Tasks widgets.
    $ui=Read-Probe
    $surface="widget-$Widget"
    $window=$ui.windows[$surface]
    $labels=@($ui.controls | Where-Object { $_.surface -eq $surface -and $_.type -eq 'label' -and $_.text -ceq $Text })
    if (!$window -or $labels.Count -ne 1 -or ![DislandAuditNative]::IsOwner($window.handle,$script:process.Id)) {
        throw "Couldn't locate the fixture widget action '$Text'."
    }
    $label=$labels[0]
    [DislandAuditNative]::Click($window.handle,[int](($label.left+$label.right)/2),[int](($label.top+$label.bottom)/2))
}

function Close-AuditSide {
    $ui=Read-Probe
    if($ui.windows.ContainsKey('side')){ Send-AuditInput 'side' 0x0010 }
}

function Invoke-DislandCases {
    Add-Case 'Dashboard' 'notch-idle' 'Idle island' 'main' { Invoke-Probe 3 }
    Sample-AuditProcess 'Idle island, no widgets'
    Add-Animation 'Motion' 'panel-open-motion' 'Island to Dashboard opening' 'main' { Invoke-Probe 3 } { Invoke-Probe 2 0 }
    Add-Animation 'Motion' 'panel-close-motion' 'Dashboard closing' 'main' { Invoke-Probe 2 0 } { Send-AuditInput 'main' 0x0100 27 }
    Add-Animation 'Motion' 'panel-reduced-motion' 'Dashboard opening with motion disabled' 'main' {
        Invoke-Probe 17 0; Invoke-Probe 3
    } { Invoke-Probe 2 0 } 'Disables the global animation setting and applies Music Player reduced motion in the temporary copy.'
    Invoke-Probe 17 1
    Add-Case 'Dashboard' 'dashboard' 'Compact Dashboard, tasks, weather, timers and recording' 'main' { Invoke-Probe 2 0 } {
        param($ui) Assert-State $ui 'page' '0'; Assert-State $ui 'expanded' '1'
    }
    Add-Case 'Dashboard' 'dashboard-more' 'System information from More' 'main' {
        Click-Label 'main' 'More'
    } { param($ui) Assert-State $ui 'dashboard-face' '2' } 'Button click'
    foreach($name in 'Neofetch','Graphical'){
        Add-Case 'Dashboard' "dashboard-system-$($name.ToLowerInvariant())" "System information $name" 'main' {
            Invoke-Probe 2 0; Click-Label 'main' 'More'; Click-Label 'main' $name
        } { param($ui) Assert-State $ui 'dashboard-face' '2'; Assert-State $ui 'system-style' $(if($name -eq 'Neofetch'){'0'}else{'1'}) } 'Button clicks'
    }
    Add-Animation 'Motion' 'dashboard-more-hover' 'Hover transition on the More button' 'main' {
        Invoke-Probe 2 0
        Send-AuditInput 'main' 0x02A3
    } {
        $point = Find-Button 'main' 'More'
        if(!$point){throw 'More was not found.'}
        $xy=(($point.y -band 65535) -shl 16) -bor ($point.x -band 65535)
        $null=[DislandAuditNative]::Send($point.handle,0x0200,0,$xy)
    }
    Add-Case 'Dashboard' 'dashboard-gear' 'Gear opens its own Settings window' 'settings' {
        Invoke-Probe 2 0; Click-Label 'main' '[icon 6]'
    } { param($ui) Assert-State $ui 'settings' '0'; if (!$ui.windows.settings) { throw 'Separate window missing.' } } 'Button click'
    Invoke-Probe 24
    Add-Case 'Dashboard' 'dashboard-power' 'Power surface' 'main' { Invoke-Probe 2 0; Click-Label 'main' '[icon 23]' } $null 'Button click' 'Review layout and labels. Power actions are left untouched.'
    Add-Case 'Dashboard' 'notch-picker' 'Middle-click panel picker' 'main' {
        Invoke-Probe 2 0; Invoke-Probe 3; $null=Wait-Rendered; Send-AuditInput 'main' 0x0208
    } { param($ui) Assert-State $ui 'nav-only' '1' } 'Middle-button window message'
    Add-Case 'Dashboard' 'picker-settings' 'Settings from the panel picker' 'settings' {
        Click-Label 'main' 'Settings'
    } { param($ui) if(!$ui.windows.settings){throw 'Settings did not open.'} } 'Button click'
    Invoke-Probe 24
    Add-Case 'Dashboard' 'panel-hide-hotkey' 'Hide then restore the open panel' 'main' {
        Invoke-Probe 2 0; $null=Wait-Rendered
        Send-AuditInput 'main' 0x0312 1
        $hidden=Read-Probe
        Assert-State $hidden 'hidden' '1'
        $null=[DislandAuditNative]::Send($script:mainWindow,0x0312,1,0)
    } { param($ui) Assert-State $ui 'hidden' '0'; Assert-State $ui 'expanded' '1' } 'WM_HOTKEY handler test' 'Physical registration and Ctrl+Alt+Space routing are covered by a manual check.'
    Add-Case 'Dashboard' 'notch-right-click' 'Right-click on the collapsed notch' 'main' {
        Invoke-Probe 3; $null=Wait-Rendered
        Send-AuditInput 'main' 0x0205
        Assert-State (Read-Probe) 'hidden' '1'
        Invoke-Probe 22
    } { param($ui) Assert-State $ui 'hidden' '0' } 'Right-button window message'
    Add-Case 'Dashboard' 'panel-only' 'Panel-only presentation with bottom edge selected' 'main' {
        Invoke-Probe 18 2; Invoke-Probe 2 0
    } { param($ui) Assert-State $ui 'panel-only' '1'; Assert-State $ui 'bottom' '1' }
    Invoke-Probe 18 0

    Add-Case 'Tasks' 'tasks-dashboard' 'Seeded incomplete and completed tasks' 'main' { Invoke-Probe 2 0 }
    Add-Case 'Tasks' 'tasks-add' 'Add a task by typing and submitting' 'main' {
        Click-Label 'main' '+ Add task'; Write-AuditText 'Added by audit'; Send-AuditInput 'main' 0x0102 13
    } { param($ui) Assert-State $ui 'tasks' '4' } 'Button and keyboard input'
    Add-Case 'Tasks' 'tasks-desktop-shared' 'Desktop widget reflects the Dashboard task count' 'widget-8' {
        Invoke-Probe 3; Invoke-Probe 7 8
    } { param($ui)
        Assert-State $ui 'tasks' '4'
        if(!($ui.controls | Where-Object { $_.surface -eq 'widget-8' -and $_.text -eq '1 / 4' })) { throw 'Task progress label did not reflect the shared list.' }
    }
    Add-Case 'Tasks' 'tasks-checkbox' 'Toggle an incomplete task in the desktop widget' 'widget-8' {
        Click-WidgetLabel 8 'Check the Shelf filters'
    } { param($ui) Assert-State $ui 'completed' '2' } 'Widget mouse handler'
    Add-Case 'Tasks' 'tasks-empty' 'Task progress with an empty list' 'widget-8' { Invoke-Probe 20 2 } {
        param($ui) Assert-State $ui 'tasks' '0'
    } 'Fixture state' 'The empty visual state is captured independently of the Clear all confirmation.'
    Invoke-Probe 20 0
    Invoke-Probe 7 -1

    Add-Case 'Timers' 'timer-focus' 'Dashboard timer edit surface' 'main' { Invoke-Probe 2 7; Invoke-Probe 23 0 }
    Add-Case 'Timers' 'timer-countdown' 'Countdown tab' 'main' { Click-Label 'main' 'Countdown' } {
        param($ui) Assert-State $ui 'timer-mode' '1'
    } 'Button click'
    Add-Case 'Timers' 'timer-stopwatch' 'Stopwatch tab' 'main' { Click-Label 'main' 'Stopwatch' } {
        param($ui) Assert-State $ui 'timer-mode' '2'
    } 'Button click'
    Add-Case 'Timers' 'timer-start' 'Start the stopwatch' 'main' { Click-Label 'main' 'Start' } {
        param($ui) Assert-State $ui 'stopwatch-running' '1'
    } 'Button click'
    Add-Case 'Timers' 'timer-lap' 'Record a lap' 'main' { Click-Label 'main' 'Lap' } {
        param($ui) Assert-State $ui 'laps' '1'
    } 'Button click'
    Add-Case 'Timers' 'timer-pause' 'Pause the stopwatch' 'main' { Click-Label 'main' 'Pause' } {
        param($ui) Assert-State $ui 'stopwatch-running' '0'
    } 'Button click'
    Add-Case 'Timers' 'timer-reset' 'Reset the stopwatch and lap display' 'main' { Click-Label 'main' 'Reset' } {
        param($ui) Assert-State $ui 'laps' '0'; Assert-State $ui 'stopwatch-running' '0'
    } 'Button click'
    Add-Animation 'Motion' 'dashboard-clock-flip' 'Dashboard timer tile flip' 'main' {
        Invoke-Probe 2 0; Invoke-Probe 23 0
    } {
        $compact=([string][char]0x21C4)
        if(Find-Button 'main' $compact){ Click-Label 'main' $compact }
        else { Click-Label 'main' ($compact+' Flip') -FindByScrolling }
    }

    Add-Case 'Music' 'music-empty' 'No media session' 'main' { Invoke-Probe 9 0; Invoke-Probe 2 1 }
    Add-Case 'Music' 'music-playing' 'Artwork, transport and synchronized lyrics' 'main' { Invoke-Probe 9 2 } {
        param($ui) Assert-State $ui 'playing' '1'
    } 'Synthetic media provider'
    Add-Case 'Music' 'music-pause' 'Playback pauses through transport click' 'main' { Click-Label 'main' '[icon 10]' } {
        param($ui) Assert-State $ui 'playing' '0'
    } 'Button click with synthetic media provider'
    Add-Case 'Music' 'music-shuffle' 'Shuffle enabled' 'main' { Click-Label 'main' 'Shuffle off' } {
        param($ui) Assert-State $ui 'shuffle' '1'
    } 'Button click with synthetic media provider'
    Add-Case 'Music' 'music-repeat-one' 'Repeat one' 'main' { Click-Label 'main' 'Repeat off' } {
        param($ui) Assert-State $ui 'repeat' '1'
    } 'Button click with synthetic media provider'
    Add-Case 'Music' 'music-repeat-all' 'Repeat all' 'main' { Click-Label 'main' 'Repeat one' } {
        param($ui) Assert-State $ui 'repeat' '2'
    } 'Button click with synthetic media provider'
    Add-Case 'Music' 'music-karaoke' 'Karaoke lyric view' 'main' { Invoke-Probe 6 0; Click-Label 'main' '[icon 2]' } {
        param($ui) Assert-State $ui 'karaoke' '1'
    } 'Button click'
    if((Read-Probe).state.karaoke -eq '1'){ Send-AuditInput 'main' 0x0100 27 }
    Add-Case 'Music' 'fullscreen-words' 'Fullscreen animated words' 'main' {
        Invoke-Probe 9 2
        Click-Label 'main' '[icon 29]'
    } { param($ui) Assert-State $ui 'full-music' '1'; Assert-State $ui 'clock-view' '0' } 'Fullscreen button'
    Add-Case 'Music' 'fullscreen-clock' 'Clock and synchronized lyric bubbles' 'main' {
        Send-AuditInput 'main' 0x0100 9
    } { param($ui) Assert-State $ui 'full-music' '1'; Assert-State $ui 'clock-view' '1' } 'Tab'
    Add-Case 'Music' 'fullscreen-lyrics' 'Synchronized fullscreen karaoke' 'main' {
        Send-AuditInput 'main' 0x0100 9
    } { param($ui) Assert-State $ui 'full-karaoke' '1' } 'Tab'
    Add-Case 'Music' 'fullscreen-cd' 'CD, seek rim and edge lighting' 'main' {
        Send-AuditInput 'main' 0x0100 9
    } { param($ui) Assert-State $ui 'cd-view' '1' } 'Tab'
    Add-Case 'Music' 'fullscreen-cd-idle' 'Disc after controls hide' 'main' {
        Start-Sleep -Milliseconds 3500
    } { param($ui) Assert-State $ui 'music-hud' '0' } 'Idle timeout'
    Add-Case 'Music' 'fullscreen-exit' 'Return to Music' 'main' {
        Send-AuditInput 'main' 0x0100 27
    } { param($ui) Assert-State $ui 'full-music' '0'; Assert-State $ui 'page' '1' } 'Escape'
    Invoke-Probe 28
    Add-Animation 'Motion' 'panel-music-shelf-motion' 'Music to Shelf slide and fade' 'main' { Invoke-Probe 2 1 } { Invoke-Probe 2 12 }

    Add-Case 'Shelf' 'shelf' 'Combined Shelf and Clipboard with synthetic items' 'main' { Invoke-Probe 2 12 }
    for($filter=0;$filter -lt 7;$filter++){
        $label=@('All','Text','Links','Images','Files','Colors','Code')[$filter]
        Add-Case 'Shelf' "shelf-$($label.ToLowerInvariant())" "Shelf filter $label" 'main' {
            Click-Label 'main' $label -TopmostLabel
        } { param($ui) Assert-State $ui 'filter' ([string]$filter) } 'Button click'
    }
    Add-Case 'Shelf' 'shelf-search' 'Shelf search with a file match' 'main' {
        Invoke-Probe 2 12; Click-Label 'main' 'All' -TopmostLabel; Invoke-Probe 20 1
    }
    Add-Case 'Shelf' 'shelf-search-cleared' 'Clear the search field' 'main' {
        Click-Label 'main' ([string][char]0xD7)
    } { param($ui)
        if(!($ui.controls | Where-Object { $_.surface -eq 'main' -and $_.text -eq 'Search Shelf and Clipboard' })){ throw 'Search placeholder did not return.' }
    } 'Button click'
    Invoke-Probe 20 3
    Add-ScrollViews 'Shelf' 'shelf' 'Combined Shelf and Clipboard' 'main' 6
    Add-Case 'Launcher and Wallpaper' 'wallpaper' 'Wallpaper gallery and sample image' 'main' { Invoke-Probe 2 3 }
    Add-Case 'Calculator' 'calculator-length' 'Feet to inches' 'calc' {
        Invoke-Probe 27 1
    } { param($ui) Assert-State $ui 'calculator-result' '60' } 'Injected hotkey and edit field'
    Add-Case 'Calculator' 'calculator-percent' 'Percentage of a value' 'calc' {
        Invoke-Probe 27 2
    } { param($ui) Assert-State $ui 'calculator-result' '225' } 'Native edit field'
    Add-Case 'Calculator' 'calculator-functions' 'Nested functions and calculator help' 'calc' {
        Invoke-Probe 27 3
    } { param($ui) Assert-State $ui 'calculator-result' '5'; Assert-State $ui 'calc-help' '1' } 'Calculator help'
    Invoke-Probe 27 0
    Add-Case 'Launcher and Wallpaper' 'apps' 'App launcher and pins' 'main' { Invoke-Probe 2 13 }
    Add-Case 'Launcher and Wallpaper' 'quick-actions' 'Quick Actions from the Dashboard ellipsis' 'main' {
        Invoke-Probe 2 0; Click-Label 'main' (([string][char]0xB7)*3)
    } { param($ui) Assert-State $ui 'quick' '1' } 'Button click'
    Add-Case 'Launcher and Wallpaper' 'quick-wallpaper' 'Filter commands with >wallpaper' 'main' {
        if((Read-Probe).state.quick -ne '1'){Invoke-Probe 13 0; $null=Wait-Rendered}
        Write-AuditText '>wallpaper'
    }
    Add-Case 'Launcher and Wallpaper' 'quick-shelf' 'Filter commands with >shelf' 'main' {
        Invoke-Probe 13 0; $null=Wait-Rendered; Write-AuditText '>shelf'
    }
    Add-Case 'Launcher and Wallpaper' 'quick-shelf-launch' 'Enter opens Shelf from the command search' 'main' {
        if((Read-Probe).state.quick -ne '1'){throw 'Quick Actions is closed.'}
        Send-AuditInput 'main' 0x0100 13
    } { param($ui) Assert-State $ui 'quick' '0'; Assert-State $ui 'page' '12' } 'Keyboard command routing'

    Add-Case 'Controls' 'controls' 'Control panel overview' 'main' { Invoke-Probe 2 8 }
    Add-ScrollViews 'Controls' 'controls' 'Control panel' 'main' 6
    Add-Case 'Controls' 'controls-wifi' 'Wi-Fi connected, secured and open rows' 'main' { Invoke-Probe 15 1 } {
        param($ui) Assert-State $ui 'control-view' '1'
    } 'Synthetic network data'
    Add-Case 'Controls' 'controls-wifi-password' 'Password prompt for a new secured network' 'main' { Click-Label 'main' 'Join' } {
        param($ui) Assert-State $ui 'edit-wifi' '1'
    } 'Button click with synthetic network data'
    Send-AuditInput 'main' 0x0100 27
    Add-Case 'Controls' 'controls-bluetooth' 'Connected and discoverable Bluetooth devices' 'main' { Invoke-Probe 15 2 } $null 'Synthetic device data'
    foreach($radio in 1,2){
        $id=@('','wifi','bluetooth')[$radio]
        Add-Case 'Controls' "controls-$id-scanning" "$id scanning" 'main' { Invoke-Probe 26 1; Invoke-Probe 15 $radio } $null 'Synthetic device data'
        Add-Case 'Controls' "controls-$id-off" "$id radio disabled" 'main' { Invoke-Probe 26 2; Invoke-Probe 15 $radio } $null 'Synthetic device data'
    }
    Invoke-Probe 26 0
    Add-Case 'Controls' 'recording-setup' 'Recorder configuration and FFmpeg controls' 'main' {
        Invoke-Probe 15 0
        Click-Label 'main' 'Recorder setup' -FindByScrolling
    } { param($ui) Assert-State $ui 'recorder-setup' '1' } 'Button click'
    Add-ScrollViews 'Controls' 'recording-setup' 'Recorder configuration' 'main' 6
    foreach($name in 'idle','running','saving','error') {
        $value=@{'idle'=0;'running'=1;'saving'=2;'error'=3}[$name]
        Add-Case 'Controls' "recording-$name" "Dashboard recorder $name" 'main' {
            Invoke-Probe 16 $value; Invoke-Probe 2 0
        } $null 'Recorder presentation fixture' 'No display or audio recording is started.'
    }
    Invoke-Probe 16 0
    Add-Case 'Controls' 'recording-start-button' 'Dashboard Start changes to Stop' 'main' {
        Invoke-Probe 2 0; Click-Label 'main' 'Start recording'
    } { param($ui) Assert-State $ui 'recorder-active' '1' } 'Button click with inert recorder' 'No display or audio recording is started.'
    Add-Case 'Controls' 'recording-stop-button' 'Dashboard Stop returns to idle' 'main' {
        Click-Label 'main' 'Stop recording'
    } { param($ui) Assert-State $ui 'recorder-active' '0' } 'Button click with inert recorder'
    Add-Case 'Controls' 'recording-history' 'Recent recordings and inline icon actions' 'main' {
        Invoke-Probe 16 0; Invoke-Probe 2 0
    } { param($ui)
        Assert-State $ui 'recording-history' '3'
        foreach($action in 'Play recording','Show recording in Explorer','Delete recording'){
            if(!(Find-Button 'main' $action -TopmostLabel)){throw "Missing recording action: $action."}
        }
    } 'Isolated recording files fixture' 'The audit never invokes Play, Show in Explorer or Delete.'
    Add-Animation 'Motion' 'recording-elapsed-motion' 'Recorder elapsed time and recording indicator' 'main' {
        Invoke-Probe 16 0; Invoke-Probe 2 0
    } { Invoke-Probe 16 1 } 'Recorder state is injected. Frames may share the same elapsed second.'
    Invoke-Probe 16 0
    Add-Case 'Controls' 'performance-confirm' 'Performance boost confirmation' 'main' {
        Invoke-Probe 15 0; Click-Label 'main' 'Boost' -FindByScrolling
    } { param($ui) Assert-State $ui 'boost-dialog' '1' } 'Button click with synthetic process candidate'
    Add-Case 'Controls' 'performance-processes' 'Show processes reveals the proposed app' 'main' {
        Click-Label 'main' 'Show processes' -FindByScrolling
    } { param($ui) Assert-State $ui 'boost-list' '1' } 'Button click with synthetic process candidate'
    Add-Case 'Controls' 'performance-cancel' 'Cancel the performance action' 'main' {
        Click-Label 'main' 'Cancel' -FindByScrolling
    } { param($ui) Assert-State $ui 'boost-dialog' '0' } 'Button click'

    Add-Case 'Widgets' 'widget-catalog' 'Widget catalog and enable controls' 'main' { Invoke-Probe 2 4 }
    Add-ScrollViews 'Widgets' 'widget-catalog' 'Widget catalog' 'main' 6
    $widgetNames=@('day-clock','clock','system','calendar','battery',$null,'photo','focus','tasks','weather','visualizer')
    for($widget=0;$widget -lt $widgetNames.Count;$widget++){
        if($widget -eq 5){continue}
        $id=$widgetNames[$widget]
        $surface="widget-$widget"
        Add-Case 'Widgets' "widget-$id" "Desktop widget: $id" $surface {
            Invoke-Probe 24; Invoke-Probe 3; Invoke-Probe 7 $widget
        }
        Add-Case 'Widget settings' "options-$id" "Widget settings: $id" 'settings' { Invoke-Probe 4 $widget }
        Add-ScrollViews 'Widget settings' "options-$id" "Widget settings: $id" 'settings' 5
    }
    Invoke-Probe 24
    foreach($gap in 0,35){
        Add-Case 'Widgets' "day-spacing-$gap" "Day clock spacing at $gap" 'widget-0' { Invoke-Probe 7 0; Invoke-Probe 19 $gap }
    }
    Invoke-Probe 19 10
    $batteryNames=@('on-battery','charging','plugged-idle','error')
    for($mode=0;$mode -lt $batteryNames.Count;$mode++){
        $id=$batteryNames[$mode]
        Add-Case 'Widgets' "battery-$id" "Battery: $id" 'widget-4' { Invoke-Probe 7 4; Invoke-Probe 8 $mode } $null 'Synthetic Windows battery flags'
    }
    Add-Animation 'Motion' 'battery-charging-motion' 'Battery charging pulse' 'widget-4' {
        Invoke-Probe 7 4; Invoke-Probe 8 2
    } { Invoke-Probe 8 1 }
    Invoke-Probe 8 -1
    $viz=@('single-string','bars','spectrum','heartbeat','multi-string')
    for($style=0;$style -lt 20;$style++){
        $id=$viz[$style%5]
        $variant=if($style -ge 15){'top-lyrics'}elseif($style -ge 10){'bottom-lyrics'}elseif($style -ge 5){'centered-lyrics'}else{'normal'}
        Add-Case 'Visualizer' "visualizer-$id-$variant" "Visualizer $id, $variant" 'widget-10' {
            Invoke-Probe 9 1; Invoke-Probe 7 10; Invoke-Probe 10 $style
            Start-Sleep -Milliseconds 220
        } { param($ui) Assert-State $ui 'visual-rows' $(if($style -ge 10){'1'}elseif($style -ge 5){'3'}else{'0'}) } 'Synthetic audio bands and timed lyrics'
    }
    Invoke-Probe 10 6
    Invoke-Probe 4 10
    Add-Case 'Visualizer' 'lyrics-controls-top' 'Place lyrics at the top during pause' 'settings' {
        Click-Label 'settings' 'Top' -FindByScrolling
    } { param($ui) Assert-State $ui 'visual-position' '0' } 'Position button'
    Add-Case 'Visualizer' 'lyrics-controls-context' 'Toggle the surrounding lines and alignment' 'settings' {
        Click-Label 'settings' 'Center text horizontally' -FindByScrolling
        Click-Label 'settings' 'Previous and next lines' -FindByScrolling
    } { param($ui) Assert-State $ui 'visual-align' '1'; Assert-State $ui 'visual-context' '1'; Assert-State $ui 'visual-rows' '3' } 'Two switches'
    Add-Case 'Visualizer' 'lyrics-controls-bottom' 'Move captions to the bottom' 'settings' {
        Invoke-Probe 5 0; Click-Label 'settings' 'Bottom' -FindByScrolling
    } { param($ui) Assert-State $ui 'visual-position' '2' } 'Position button'
    Add-Case 'Visualizer' 'lyrics-controls-center' 'Restore mirrored centered lyrics' 'settings' {
        Invoke-Probe 5 0; Click-Label 'settings' 'Center' -FindByScrolling
    } { param($ui) Assert-State $ui 'visual-position' '1' } 'Position button'
    Invoke-Probe 24
    Add-Animation 'Motion' 'visualizer-spectrum-motion'  'Live animation with synthetic spectrum bands' 'widget-10' {
        Invoke-Probe 7 10; Invoke-Probe 10 2
    } { Invoke-Probe 10 7 }
    $styles=@('flip','digital','ring')
    for($style=0;$style -lt 3;$style++){
        $id=$styles[$style]
        foreach($runState in 0,1,2){
            $stateName=@('ready','running','paused')[$runState]
            Add-Case 'Timers' "focus-$id-$stateName" "Focus widget $id, $stateName" 'widget-7' {
                Invoke-Probe 7 7; Invoke-Probe 23 0; Invoke-Probe 11 $style; Invoke-Probe 21 $runState
            }
        }
    }
    Add-Case 'Timers' 'focus-flip-mode' 'Focus widget Flip switches to Countdown' 'widget-7' {
        Invoke-Probe 23 0; Click-WidgetLabel 7 'Flip'
    } { param($ui) Assert-State $ui 'widget-timer-mode' '1' } 'Widget mouse handler'
    Add-Case 'Timers' 'focus-scroll-minutes' 'Mouse wheel changes the Focus minute digits' 'widget-7' {
        Invoke-Probe 21 0; Invoke-Probe 23 0
        $ui=Read-Probe
        $w=$ui.windows['widget-7']
        $script:beforeFocusSeconds=[int]$ui.state['focus-seconds']
        if(!$w -or ![DislandAuditNative]::IsOwner($w.handle,$script:process.Id)){throw 'Focus widget window is missing.'}
        [DislandAuditNative]::Wheel($w.handle,[int]($w.width*.33),[int]($w.height*.44),120)
    } { param($ui) Assert-State $ui 'focus-seconds' ([string]($script:beforeFocusSeconds+60)) } 'Widget mouse-wheel handler'
    Invoke-Probe 7 -1

    $groupNames=@('appearance','layout','shortcuts','music','wallpaper','updates','widgets','controls','karaoke')
    for($settingsIndex=0;$settingsIndex -lt $groupNames.Count;$settingsIndex++){
        $id=$groupNames[$settingsIndex]
        Add-Case 'Settings' "settings-$id" "Standalone Settings: $id" 'settings' {
            Invoke-Probe 4 (20+$settingsIndex)
        } { param($ui) Assert-State $ui 'settings' ([string]$settingsIndex) }
        Add-ScrollViews 'Settings' "settings-$id" "Settings: $id" 'settings' 5
    }
    Invoke-Probe 4 20
    foreach($theme in 'Default','Neumorphism','Neobrutalism','Bento grid','Glass'){
        $material=@{Default='5';Neumorphism='6';Neobrutalism='7';'Bento grid'='8';Glass='4'}[$theme]
        $styleName=$theme.ToLowerInvariant().Replace(' ','-')
        Add-Case 'Settings' "theme-$styleName" "$theme style" 'settings' {
            Invoke-Probe 5 0; Click-Label 'settings' $theme -FindByScrolling
        } { param($ui) Assert-State $ui 'material' $material } 'Button click'
        foreach($tone in 'Light','Dark','System default','Wallpaper default'){
            $modeValue=@{Light='0';Dark='1';'System default'='2';'Wallpaper default'='3'}[$tone]
            $toneName=$tone.ToLowerInvariant().Replace(' ','-')
            foreach($bg in 1,2){
                Add-Case 'Settings' "theme-$styleName-$toneName-$bg" "$theme / $tone / blue wallpaper $bg" 'settings' {
                    if($bg -eq 1){Invoke-Probe 5 0; Click-Label 'settings' $tone -FindByScrolling}
                    Invoke-Probe 29 $bg
                } {
                    param($ui)
                    $bright=if($bg -eq 1){'1'}else{'0'}
                    $want=@{Light='1';Dark='0';'System default'=$ui.state['windows-light'];'Wallpaper default'=$bright}[$tone]
                    Assert-State $ui 'material' $material
                    Assert-State $ui 'mode' $modeValue
                    Assert-State $ui 'sample-failed' '0'
                    Assert-State $ui 'blue-panel' '1'
                    Assert-State $ui 'wallpaper-light' $bright
                    Assert-State $ui 'light' $want
                } 'Style and mode click with isolated wallpaper fixtures'
            }
        }
    }
    Invoke-Probe 29 0
    Add-Case 'Settings' 'layout-centered-toggle' 'Centered floating panels toggle' 'settings' {
        Invoke-Probe 4 21
        $script:wantCentered=1-[int](Read-Probe).state.centered
        Click-Label 'settings' 'Centered floating panels'
    } { param($ui) Assert-State $ui 'centered' ([string]$script:wantCentered) } 'Button click'
    if((Read-Probe).state.centered -eq '0'){ Click-Label 'settings' 'Centered floating panels' }
    Invoke-Probe 24

    Add-Case 'Controls' 'notification-empty' 'Windows-style side panel without Disland alerts' 'side' {
        Close-AuditSide; Invoke-Probe 14 0
    }
    Add-Case 'Controls' 'notification-alerts' 'Side panel with sample alerts and sliders' 'side' {
        Close-AuditSide; Invoke-Probe 14 1
    }
    Add-Case 'Controls' 'notification-clear' 'Clear Disland alert history' 'side' {
        Click-Label 'side' 'Clear DIsland alerts'
    } { param($ui) Assert-State $ui 'alerts' '0' } 'Button click'
    Close-AuditSide
    Invoke-Probe 24
    Invoke-Probe 3
    Sample-AuditProcess 'Idle after UI traversal, no widgets'
}

function Add-DislandManualCases {
    Add-Manual 'Calculator' 'manual-alt-enter' 'Global calculator' 'Use Alt+Enter outside DIsland. Test a pasted expression, Enter to copy, history with arrows, Escape to return and disabling the shortcut.'
    Add-Manual 'Music' 'manual-full-music' 'Fullscreen music and lyrics' 'Check F11, Tab, seeking, Escape, no artwork, missing lyrics, local word times, reduced motion, screen edges and scaling on each monitor.'
    Add-Manual 'Settings' 'manual-wallpaper-tones' 'Live wallpaper and Windows mode changes' 'Use each style with Wallpaper default. Switch between a light and dark wallpaper, including overwriting a file at the same path. Select System default and toggle Windows app mode. Confirm fixed modes keep their tone while the wallpaper hue updates. Restart and verify both selections persist.'
    Add-Manual 'Dashboard' 'manual-hotkeys' 'Physical hotkeys, right-click boundaries and Panel-only hover' 'In the released app, verify Ctrl+Alt+Space with the panel open and while hidden. Right-click the notch, a blank region in a panel, and a task row. Toggle Panel only and point at the top and bottom reveal targets. Capture the opening, hidden and restored states.'
    Add-Manual 'Dashboard' 'manual-dashboard-editing' 'Dashboard customization' 'Try editing the profile, weather city, calendar month, and Dashboard cards. Check both system views from More, power confirmation cancellation, tile reorder, hide, replace and restore.'
    Add-Manual 'Tasks' 'manual-task-menu' 'Task right-click and clear confirmation' 'With disposable tasks, try Delete task on completed and incomplete rows in both surfaces. Try cancelling then confirming Clear all. Confirm the dashboard and widget agree after restarting.'
    Add-Manual 'Widgets' 'manual-widget-geometry' 'Drag, snap, resize, opacity, shape and position locking' 'Use the size grip, drag to work-area edges and beside another widget, lock it, and compare persistence after restart at 100% and 150% DPI. Make a screenshot of the Anurati and fallback previews, then try typing a font prefix and using autocomplete.'
    Add-Manual 'Widgets' 'manual-centered-lyrics' 'Centered lyrics and mirrored audio' 'Load timed lyrics and verify the center column, full-height side spans, line wrapping, scrolling and click to seek.'
    Add-Manual 'Launcher and Wallpaper' 'manual-live-audio' 'Wallpaper mute and restore' 'Set Lively to 37%, mute in the gallery and unmute in Settings. Verify the saved level, system volume and library count.'
    Add-Manual 'Widgets' 'manual-desktop-visibility' 'Win+D, fullscreen, and monitor changes' 'In the released build with widgets enabled, use physical Win+D, restore an app, then enter true fullscreen. Check widgets on each monitor, taskbar work area, and whether any widget steals focus.'
    Add-Manual 'Timers' 'manual-timer-edges' 'Timer digit editing and expiry' 'Enter a value in the flip digits, scroll minutes and seconds separately, and check 00 and boundary values. Verify completion notifications, focus mode switch, paused timers and stopwatch laps.'
    Add-Manual 'Music' 'manual-live-media' 'Media provider, audio visualizer and real lyric sync' 'Play a track in a supported Windows media app. Check play/pause, seek, previous/next, shuffle/repeat availability, cover/GIF, lyric lookup/LRC and alignment over several lines. Test active and silent visualizer states.'
    Add-Manual 'Shelf' 'manual-shelf-transfers' 'Live Shelf drop, clipboard copy and drag-out' 'Use disposable files and text. Try mixed selection, a file dragged back out, Copy, undo, search, each type card, and accepting or cancelling Clear. Confirm original files survive removing Shelf entries.'
    Add-Manual 'Launcher and Wallpaper' 'manual-wallpaper-launch' 'Live wallpaper apply and launcher entries' 'Verify pin/unpin, actual app launch and > shortcuts. Use temporary wallpaper assets and check file pickers, display fit modes, safe cancel behavior and Lively handoff if available.'
    Add-Manual 'Controls' 'manual-recording' 'FFmpeg recording lifecycle' 'In an empty desktop session, use the released build to start and stop a short test recording. Verify elapsed time, file playback, Explorer location and Recycle Bin from the recording rows. Exercise region and fullscreen capture and system audio if configured.'
    Add-Manual 'Controls' 'manual-network' 'Real Wi-Fi and Bluetooth integration' 'On a disposable network/device, test radio changes, live scans, joining a secured network, connection feedback, disconnect and the Windows Bluetooth connection fallback. Avoid capturing actual passwords.'
    Add-Manual 'Controls' 'manual-volume-color' 'Volume boost, microphone, brightness, color picker and Game Mode' 'Use a safe audio level. Check the 100–200% range when supported, feedback for unsupported amplification, restore volume and microphone state, and verify the Windows Game Mode link and RGB/clipboard picker.'
    Add-Manual 'Controls' 'manual-performance-confirm' 'Performance boost review and consent' 'Use a disposable app with no unsaved work. Capture the confirmation and Show processes list, cancel once, then confirm only the chosen disposable app can be closed. Check app recovery and CPU/memory separately.'
    Add-Manual 'Settings' 'manual-startup-update' 'Sign-in startup, update confirmation, and persistence' 'Check startup and restore it afterward if changed. In the released app, test update acknowledgement, failed or offline checks, and settings persistence. Inspect battery and high-DPI motion on the target hardware.'
}
