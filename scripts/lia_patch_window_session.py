import pathlib


def replace(path, old, new):
    p = pathlib.Path(path)
    text = p.read_text()
    if new in text:
        return
    if old not in text:
        raise SystemExit(f"{path}: anchor not found")
    p.write_text(text.replace(old, new, 1))


replace(
    "app/fullscreen.blood",
    """pub fn Screen.toggle_fullscreen(mut s: Screen) {
    s.fullscreen = !s.fullscreen
    if s.fullscreen && s.pages > 0u64 && s.view_mode is ViewMode.Continuous {
        s.scroll_page_request = .Some(s.page.index().to_u64())
    }
    s.invalidate_render()
}""",
    """pub fn Screen.toggle_fullscreen(mut s: Screen) {
    s.fullscreen = !s.fullscreen
    // Both directions change the chrome height: re-anchor after the new layout is ready.
    if s.pages > 0u64 && s.view_mode is ViewMode.Continuous {
        s.scroll_page_request = .Some(s.page.index().to_u64())
    }
    s.invalidate_render()
}""",
)

replace(
    "app/session.blood",
    """/// Session file body for the current tabs: paths only, blank tabs and
/// duplicates skipped, active tab counted among the stored entries.
pub fn Screen.session_body(s: Screen) -> str {
    let paths = Vec.new<str>()
    let active = 0u64
    for i in 0..s.tabs.len() {
        let path = tab_session_path(s, i)
        if path.is_empty() || paths.contains(path.clone()) { continue }
        if i == s.active_at { active = paths.len() }
        if paths.len() < SESSION_CAP { paths.push(path) }
    }
    session_text(paths, active)
}""",
    """fn session_path_position(paths: Vec<str>, path: str) -> Option<u64> {
    for i in 0..paths.len() {
        if paths[i] == path { return .Some(i) }
    }
    .None
}

/// Session file body for the current tabs: paths only, blank tabs and
/// duplicates skipped; a repeated active path points at the stored entry.
pub fn Screen.session_body(s: Screen) -> str {
    let paths = Vec.new<str>()
    let active = 0u64
    for i in 0..s.tabs.len() {
        let path = tab_session_path(s, i)
        if path.is_empty() { continue }
        let existing = session_path_position(paths, path.clone())
        if existing is .Some(pos) {
            if i == s.active_at { active = pos }
            continue
        }
        if i == s.active_at { active = paths.len() }
        if paths.len() < SESSION_CAP { paths.push(path) }
    }
    session_text(paths, active)
}""",
)

replace(
    "app/main.blood",
    """        let next_bounds = if toggled { bounds } else { track_window_geometry(mut sh, mut screen, bounds, window) }
        if screen.page_count() > 0u64 {
            if screen.take_scroll_page_request() is .Some(page) {
                let ready = ui.Scene.rect_of(scene, stage_scroll_id()) is .Some(_)
                if screen.view_mode is ViewMode.Continuous && !ready {
                    screen.scroll_page_request = .Some(page)
                } else {
                    let target = if screen.view_mode is ViewMode.Continuous {
                        continuous_scroll_target(screen.page_layouts(), page)
                    } else { 0.0 }
                    let current = ui.Scene.scroll_of(scene, stage_scroll_id())
                    let delta = target - current
                    if delta.abs() > 0.5 {
                        let area = stage_size_with(window, screen.sidebar_visible(), screen.chrome_visible())
                        let side = if screen.sidebar_visible() { SIDEBAR_W + SIDEBAR_GAP } else { 0.0 }
                        let x = BODY_PAD_X + side + area.width * 0.5
                        let y = TOPBAR_H + COMMAND_H + 2.0 * RULE_H + area.height * 0.5
                        scene.input(mut screen, ui.Input.Wheel { x, y, dy: delta, dx: 0.0, phase: ui.ScrollPhase.None, momentum_phase: ui.ScrollPhase.None, precise: false })
                    }
                }
            }
            if screen.view_mode is ViewMode.Continuous {
                let top = ui.Scene.scroll_of(scene, stage_scroll_id())
                screen.sync_continuous(top, window)
            }
        }""",
    """        let next_bounds = if toggled { bounds } else { track_window_geometry(mut sh, mut screen, bounds, window) }
        // Wait for the new chrome and window size to be laid out before re-anchoring.
        let layout_stable = !toggled && !resized
        if screen.page_count() > 0u64 {
            if layout_stable {
                if screen.take_scroll_page_request() is .Some(page) {
                    let ready = ui.Scene.rect_of(scene, stage_scroll_id()) is .Some(_)
                    if screen.view_mode is ViewMode.Continuous && !ready {
                        screen.scroll_page_request = .Some(page)
                    } else {
                        let target = if screen.view_mode is ViewMode.Continuous {
                            continuous_scroll_target(screen.page_layouts(), page)
                        } else { 0.0 }
                        let current = ui.Scene.scroll_of(scene, stage_scroll_id())
                        let delta = target - current
                        if delta.abs() > 0.5 {
                            let area = stage_size_with(window, screen.sidebar_visible(), screen.chrome_visible())
                            let side = if screen.sidebar_visible() { SIDEBAR_W + SIDEBAR_GAP } else { 0.0 }
                            let x = BODY_PAD_X + side + area.width * 0.5
                            let y = TOPBAR_H + COMMAND_H + 2.0 * RULE_H + area.height * 0.5
                            scene.input(mut screen, ui.Input.Wheel { x, y, dy: delta, dx: 0.0, phase: ui.ScrollPhase.None, momentum_phase: ui.ScrollPhase.None, precise: false })
                        }
                    }
                }
            }
            if screen.view_mode is ViewMode.Continuous && layout_stable && screen.scroll_page_request is .None {
                let top = ui.Scene.scroll_of(scene, stage_scroll_id())
                screen.sync_continuous(top, window)
            }
        }""",
)

replace(
    "app/main.blood",
    """fn restore_session_tabs(mut s: Screen, raw: str) -> bool needs { std.sys.Fs } {
    let state = parse_session(raw)
    if state.paths.len() == 0u64 { return false }
    let loaded = Vec.new<bool>()
    for _ in 0..state.paths.len() { loaded.push(false) }
    let count = 0u64
    for i in 0..state.paths.len() {
        let path = state.paths[i].clone()
        if count > 0u64 { s.add_tab() }
        if load_doc(mut s, path) is .None {
            loaded[i] = true
            count = count + 1u64
        } else if count > 0u64 {
            s.close_tab()
        }
    }
    if count == 0u64 { return false }
    match session_active_after(loaded.view_of(), state.active) {
        .Some(pos) => s.activate_tab(pos),
        .None => (),
    }
    s.remember_session()
    true
}""",
    """fn restore_session_tabs(mut s: Screen, raw: str) -> bool needs { std.sys.Fs } {
    let state = parse_session(raw)
    if state.paths.len() == 0u64 { return false }
    let saved_recovery = s.recovery_raw.clone()
    let loaded = Vec.new<bool>()
    for _ in 0..state.paths.len() { loaded.push(false) }
    let count = 0u64
    for i in 0..state.paths.len() {
        let path = state.paths[i].clone()
        if count > 0u64 { s.add_tab() }
        if load_doc(mut s, path) is .None {
            s.recovery_raw = saved_recovery.clone()
            loaded[i] = true
            count = count + 1u64
        } else if count > 0u64 {
            s.close_tab()
        }
    }
    if count == 0u64 { return false }
    match session_active_after(loaded.view_of(), state.active) {
        .Some(pos) => s.activate_tab(pos),
        .None => (),
    }
    s.recovery_raw = "".clone()
    s.remember_recovery()
    s.remember_session()
    true
}""",
)

print("lia fix applied")
