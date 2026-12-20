#!/usr/bin/env python3
"""Customize only the pinned, Apache-licensed J2ME compatibility runtime."""
from pathlib import Path
import sys

root = Path(sys.argv[1])
java = root / "app/src/main/java"
def patch(path, pairs):
    s = path.read_text()
    for before, after in pairs:
        n = s.count(before)
        if n != 1:
            raise RuntimeError(f"{path}: expected one marker, found {n}: {before[:100]!r}")
        s = s.replace(before, after, 1)
    path.write_text(s)

patch(root / "app/build.gradle.kts", [
    ('applicationId = "com.example.androidlet.${apkName.lowercase()}"',
     'applicationId = "com.example.androidlet.${apkName.lowercase()}.touch"'),
    ('resValue("string", "app_name", midletName)',
     'resValue("string", "app_name", "$midletName Touch")')
])

patch(java / "javax/microedition/shell/MicroLoader.java", [
    ("""		if (params == null) {
			return false;
		}
		Display.initDisplay();""",
     """		if (params == null) {
			if (BuildConfig.FULL_EMULATOR) return false;
			ensureDirectory(config);
			params = new ProfileModel(config);
			ProfilesManager.saveConfig(params);
		}
		if (!BuildConfig.FULL_EMULATOR) {
			params.showKeyboard = true;
			params.touchInput = true;
			params.screenBackgroundColor = 0x11181C;
			params.vkButtonShape = 0;
			params.vkAlpha = 230;
			params.vkBgColor = 0x263439;
			params.vkFgColor = 0xFFFFFF;
			params.vkBgColorSelected = 0xE6B65A;
			params.vkFgColorSelected = 0x11181C;
			params.vkOutlineColor = 0xA9B7B1;
			params.vkHideDelay = 0;
			params.vkForceOpacity = false;
			params.vkFeedback = false;
			ProfilesManager.saveConfig(params);
		}
		Display.initDisplay();""")
])

patch(java / "javax/microedition/shell/MicroActivity.java", [
    ('actionBarEnabled = sp.getBoolean(PREF_TOOLBAR, false);',
     'actionBarEnabled = BuildConfig.FULL_EMULATOR && sp.getBoolean(PREF_TOOLBAR, false);'),
    ('statusBarEnabled = sp.getBoolean(PREF_STATUSBAR, false);',
     'statusBarEnabled = BuildConfig.FULL_EMULATOR && sp.getBoolean(PREF_STATUSBAR, false);'),
    ('private void setOrientation(int orientation) {',
     '''private void setOrientation(int orientation) {
		if (!BuildConfig.FULL_EMULATOR) {
			setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_SENSOR_PORTRAIT);
			return;
		}'''),
    ('public void showExitConfirmation() {',
     '''public void showExitConfirmation() {
		if (!BuildConfig.FULL_EMULATOR) {
			new AlertDialog.Builder(this)
					.setTitle("Thoát game?")
					.setMessage("Bạn muốn thoát về màn hình chính?")
					.setPositiveButton("Thoát", (d, w) -> {
						hideSoftInput();
						MidletThread.destroyApp();
					})
					.setNegativeButton("Tiếp tục", null)
					.show();
			return;
		}'''),
    ('public void openOptionsMenu() {',
     '''public void openOptionsMenu() {
		if (!BuildConfig.FULL_EMULATOR) {
			showExitConfirmation();
			return;
		}'''),
    ('public boolean onCreateOptionsMenu(Menu menu) {',
     '''public boolean onCreateOptionsMenu(Menu menu) {
		if (!BuildConfig.FULL_EMULATOR) return false;'''),
    ('public boolean onPrepareOptionsMenu(Menu menu) {',
     '''public boolean onPrepareOptionsMenu(Menu menu) {
		if (!BuildConfig.FULL_EMULATOR) return false;''')
])

# Preserve game inputs: movement sends the original directional keycodes,
# A sends numeric 5, and the 123 tab exposes the entire game keypad.
code = r'''
	// Touch-only game controller; the original MIDlet and keycodes are unchanged.
	private final RectF touchStick = new RectF();
	private final RectF touchKnob = new RectF();
	private final RectF touchToggle = new RectF();
	private final RectF touchPanel = new RectF();
	private int stickPointer = -1, togglePointer = -1, stickDirection = -1;
	private float stickX, stickY, stickRadius;
	private boolean numericPanel;
	private final int[] stickDirections = {
		KEY_RIGHT, KEY_DOWN_RIGHT, KEY_DOWN, KEY_DOWN_LEFT,
		KEY_LEFT, KEY_UP_LEFT, KEY_UP, KEY_UP_RIGHT
	};
	private final int[] numberGrid = {
		KEY_NUM1, KEY_NUM2, KEY_NUM3, KEY_STAR,
		KEY_NUM4, KEY_NUM5, KEY_NUM6, KEY_NUM0,
		KEY_NUM7, KEY_NUM8, KEY_NUM9, KEY_POUND
	};

	private void redrawTouch() {
		if (overlayView != null) overlayView.postInvalidate();
	}

	private void placeTouch(int index, float x, float y, float r) {
		VirtualKey key = keypad[index];
		key.visible = true;
		key.opaque = false;
		key.rect.set(x-r, y-r, x+r, y+r);
		key.corners = Math.round(r);
	}

	private void layoutTouchControls() {
		if (screen == null) return;
		float m = Math.min(screen.width(), screen.height());
		float l = screen.left, r = screen.right, b = screen.bottom;
		float cx = screen.centerX();
		float top = b - .49f * m;
		touchPanel.set(l, top, r, b);
		for (VirtualKey key : keypad) key.visible = false;
		float row = top + .065f*m;
		placeTouch(KEY_SOFT_LEFT, l + .1f*m, row, .046f*m);
		placeTouch(KEY_SOFT_RIGHT, r - .1f*m, row, .046f*m);
		touchToggle.set(cx-.093f*m, row-.042f*m, cx+.093f*m, row+.042f*m);

		if (numericPanel) {
			for (int i = 0; i < numberGrid.length; i++) {
				int col = i % 4, rr = i / 4;
				placeTouch(numberGrid[i], cx + (col - 1.5f)*.19f*m,
						b - (.075f + (2-rr)*.125f)*m, .052f*m);
			}
			// Fire/confirm is still available separately from the 5 button.
			placeTouch(KEY_FIRE, r - .042f*m, b - .075f*m, .035f*m);
		} else {
			stickRadius = .156f*m;
			stickX = l + .2f*m;
			stickY = b - .195f*m;
			touchStick.set(stickX-stickRadius, stickY-stickRadius,
					stickX+stickRadius, stickY+stickRadius);
			setKnob(stickX, stickY);
			float ax = r-.125f*m, ay = b-.126f*m;
			placeTouch(KEY_NUM5, ax, ay, .088f*m);
			placeTouch(KEY_NUM1, ax-.192f*m, ay-.085f*m, .049f*m);
			placeTouch(KEY_NUM3, ax-.103f*m, ay-.197f*m, .049f*m);
			placeTouch(KEY_NUM7, ax+.035f*m, ay-.197f*m, .049f*m);
			placeTouch(KEY_NUM9, ax-.192f*m, ay+.047f*m, .049f*m);
			placeTouch(KEY_FIRE, cx, b-.065f*m, .043f*m);
		}
		redrawTouch();
	}

	private void setKnob(float x, float y) {
		float kr = stickRadius * .39f;
		touchKnob.set(x-kr,y-kr,x+kr,y+kr);
	}

	private void setStickDirection(int next) {
		if (next == stickDirection) return;
		if (target != null && stickDirection >= 0) keypad[stickDirection].onUp();
		stickDirection = next;
		if (target != null && next >= 0) keypad[next].onDown();
	}

	private void moveStick(float x, float y) {
		float dx = x-stickX, dy = y-stickY;
		float dist = (float)Math.hypot(dx,dy);
		float scale = dist == 0 ? 0 : Math.min(1, stickRadius*.61f/dist);
		setKnob(stickX+dx*scale, stickY+dy*scale);
		if (dist < stickRadius*.20f) {
			setStickDirection(-1);
		} else {
			int sector = (int)Math.floor(Math.atan2(dy,dx)/(Math.PI/4) + .5);
			setStickDirection(stickDirections[(sector+8)%8]);
		}
		redrawTouch();
	}

	private void releaseTouchInputs() {
		setStickDirection(-1);
		stickPointer = -1;
		togglePointer = -1;
		setKnob(stickX, stickY);
		for (int i = 0; i < associatedKeys.length; i++) {
			VirtualKey k = associatedKeys[i];
			associatedKeys[i] = null;
			if (k != null && target != null) k.onUp();
		}
		redrawTouch();
	}

	private boolean touchPressed(int id, float x, float y) {
		if (target == null || screen == null || id < 0 || id >= associatedKeys.length) return false;
		if (touchToggle.contains(x,y)) {
			releaseTouchInputs();
			togglePointer = id;
			numericPanel = !numericPanel;
			layoutTouchControls();
			return true;
		}
		if (!numericPanel && stickPointer < 0 &&
				Math.hypot(x-stickX,y-stickY) <= stickRadius*1.10f) {
			stickPointer = id;
			moveStick(x,y);
			return true;
		}
		for (VirtualKey k : keypad) {
			if (!k.contains(x,y)) continue;
			for (VirtualKey held : associatedKeys) if (held == k) return true;
			associatedKeys[id] = k;
			k.onDown();
			vibrate();
			redrawTouch();
			return true;
		}
		return false;
	}

	private boolean touchDragged(int id, float x, float y) {
		if (id < 0 || id >= associatedKeys.length) return false;
		if (id == stickPointer && target != null) {
			moveStick(x,y);
			return true;
		}
		return id == togglePointer || associatedKeys[id] != null;
	}

	private boolean touchReleased(int id) {
		if (id < 0 || id >= associatedKeys.length) return false;
		if (id == togglePointer) {
			togglePointer = -1;
			return true;
		}
		if (id == stickPointer) {
			stickPointer = -1;
			setStickDirection(-1);
			setKnob(stickX,stickY);
			redrawTouch();
			return true;
		}
		VirtualKey k = associatedKeys[id];
		associatedKeys[id] = null;
		if (k != null) {
			if (target != null) k.onUp();
			redrawTouch();
			return true;
		}
		return false;
	}

	private void paintTouch(CanvasWrapper g) {
		if (screen == null) return;
		g.setFillColor(0xFF11181C);
		g.fillRect(touchPanel);
		g.setFillColor(0xFF263439);
		g.setDrawColor(0xFF899C97);
		g.fillRoundRect(touchToggle, 10, 10);
		g.drawRoundRect(touchToggle, 10, 10);
		g.setTextColor(0xFFF1E8D0);
		g.drawString(numericPanel ? "GAME" : "123",touchToggle.centerX(),touchToggle.centerY());
		if (!numericPanel) {
			g.setFillColor(0xFF202B30);
			g.setDrawColor(0xFF839792);
			g.fillArc(touchStick,0,360);
			g.drawArc(touchStick,0,360);
			g.setTextColor(0xFFB0BCB8);
			g.drawString(ARROW_UP,stickX,stickY-stickRadius*.75f);
			g.drawString(ARROW_DOWN,stickX,stickY+stickRadius*.75f);
			g.drawString(ARROW_LEFT,stickX-stickRadius*.75f,stickY);
			g.drawString(ARROW_RIGHT,stickX+stickRadius*.75f,stickY);
			g.setFillColor(stickDirection >= 0 ? 0xFFD8AE61 : 0xFFA4ADA3);
			g.setDrawColor(0xFFE6E0CC);
			g.fillArc(touchKnob,0,360);
			g.drawArc(touchKnob,0,360);
		}
		for (VirtualKey key : keypad) if (key.visible) key.paint(g);
	}
'''

patch(java / "javax/microedition/lcdui/keyboard/VirtualKeyboard.java", [
    ('import ru.playsoftware.j2meloader.config.Config;',
     'import ru.playsoftware.j2meloader.BuildConfig;\nimport ru.playsoftware.j2meloader.config.Config;'),
    ('public VirtualKeyboard(ProfileModel settings) {', code+'\n\tpublic VirtualKeyboard(ProfileModel settings) {'),
    ('public void resize(RectF screen, float left, float top, float right, float bottom) {',
     '''public void resize(RectF screen, float left, float top, float right, float bottom) {
		if (!BuildConfig.FULL_EMULATOR) {
			releaseTouchInputs();
			this.screen = screen;
			virtualScreen.set(left,top,right,bottom);
			layoutTouchControls();
			return;
		}'''),
    ('public boolean isPhone() {', 'public boolean isPhone() {\n\t\tif (!BuildConfig.FULL_EMULATOR) return true;'),
    ('public float getPhoneKeyboardHeight(float w, float h) {',
     'public float getPhoneKeyboardHeight(float w, float h) {\n\t\tif (!BuildConfig.FULL_EMULATOR) return .49f * Math.min(w,h);'),
    ('public void setTarget(Canvas canvas) {',
     'public void setTarget(Canvas canvas) {\n\t\tif (!BuildConfig.FULL_EMULATOR && target != canvas) releaseTouchInputs();'),
    ('public void paint(CanvasWrapper g) {',
     'public void paint(CanvasWrapper g) {\n\t\tif (!BuildConfig.FULL_EMULATOR) { paintTouch(g); return; }'),
    ('public boolean pointerPressed(int pointer, float x, float y) {',
     'public boolean pointerPressed(int pointer, float x, float y) {\n\t\tif (!BuildConfig.FULL_EMULATOR) return touchPressed(pointer,x,y);'),
    ('public boolean pointerDragged(int pointer, float x, float y) {',
     'public boolean pointerDragged(int pointer, float x, float y) {\n\t\tif (!BuildConfig.FULL_EMULATOR) return touchDragged(pointer,x,y);'),
    ('public boolean pointerReleased(int pointer, float x, float y) {',
     'public boolean pointerReleased(int pointer, float x, float y) {\n\t\tif (!BuildConfig.FULL_EMULATOR) return touchReleased(pointer);'),
    ('public void cancel() {',
     'public void cancel() {\n\t\tif (!BuildConfig.FULL_EMULATOR) releaseTouchInputs();'),
    ('g.drawString(label, rect.centerX(), rect.centerY());',
     '''String caption = label;
			if (!BuildConfig.FULL_EMULATOR) {
				if (!numericPanel && keyCode == Canvas.KEY_NUM5) caption = "A";
				if (keyCode == Canvas.KEY_FIRE) caption = "OK";
			}
			g.drawString(caption, rect.centerX(), rect.centerY());''')
])
print("Touch controller, automatic profile and standalone launcher configured.")
