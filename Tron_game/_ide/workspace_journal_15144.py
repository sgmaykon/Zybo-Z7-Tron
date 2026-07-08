# 2026-07-06T15:14:59.475220100
import vitis

client = vitis.create_client()
client.set_workspace(path="Tron_game")

platform = client.create_platform_component(name = "platform",hw_design = "$COMPONENT_LOCATION/../design_1_hmdi_btns_final.xsa",os = "standalone",cpu = "ps7_cortexa9_0",domain_name = "standalone_ps7_cortexa9_0",compiler = "gcc")

comp = client.create_app_component(name="app_component",platform = "$COMPONENT_LOCATION/../platform/export/platform/platform.xpfm",domain = "standalone_ps7_cortexa9_0")

comp = client.get_component(name="app_component")
status = comp.import_files(from_loc="$COMPONENT_LOCATION/../../workspace/teste_hdmi_btns", files=["src"], dest_dir_in_cmp = "app_component", is_skip_copy_sources = False)

platform = client.get_component(name="platform")
status = platform.build()

comp = client.get_component(name="app_component")
comp.build()

status = platform.build()

comp.build()

comp = client.get_component(name="app_component")
comp.set_app_config(key = "USER_COMPILE_SOURCES", values = ["Tron_logic.c", "timer_ps/timer_ps.c", "display_ctrl/display_ctrl.c", "drawing.c", "dynclk/dynclk.c", "intc/intc.c", "main.c", "video_capture/video_capture.c"])

comp.set_app_config(key = "USER_COMPILE_SOURCES", values = ["Tron_logic.c", "timer_ps/timer_ps.c", "display_ctrl/display_ctrl.c", "drawing.c", "dynclk/dynclk.c", "intc/intc.c", "main.c", "video_capture/video_capture.c", "C:/Users/821653/Downloads/Tron_game/app_component/src/drawing.c"])

comp.set_app_config(key = "USER_COMPILE_SOURCES", values = ["Tron_logic.c", "timer_ps/timer_ps.c", "display_ctrl/display_ctrl.c", "drawing.c", "dynclk/dynclk.c", "intc/intc.c", "main.c", "video_capture/video_capture.c"])

comp.set_app_config(key = "USER_COMPILE_SOURCES", values = ["Tron_logic.c", "timer_ps/timer_ps.c", "display_ctrl/display_ctrl.c", "drawing.c", "dynclk/dynclk.c", "intc/intc.c", "main.c", "video_capture/video_capture.c"])

comp.set_app_config(key = "USER_COMPILE_SOURCES", values = ["Tron_logic.c", "timer_ps/timer_ps.c", "display_ctrl/display_ctrl.c", "drawing.c", "dynclk/dynclk.c", "intc/intc.c", "main.c", "video_capture/video_capture.c", "C:/Users/821653/Downloads/Tron_game/app_component/src/drawing.c"])

comp.set_app_config(key = "USER_COMPILE_SOURCES", values = ["Tron_logic.c", "timer_ps/timer_ps.c", "display_ctrl/display_ctrl.c", "drawing.c", "dynclk/dynclk.c", "intc/intc.c", "main.c", "video_capture/video_capture.c"])

comp.set_app_config(key = "USER_COMPILE_SOURCES", values = ["Tron_logic.c", "timer_ps/timer_ps.c", "display_ctrl/display_ctrl.c", "drawing.c", "dynclk/dynclk.c", "intc/intc.c", "main.c", "video_capture/video_capture.c"])

comp.set_app_config(key = "USER_COMPILE_SOURCES", values = ["Tron_logic.c", "timer_ps/timer_ps.c", "display_ctrl/display_ctrl.c", "drawing.c", "dynclk/dynclk.c", "intc/intc.c", "main.c", "video_capture/video_capture.c"])

comp.set_app_config(key = "USER_COMPILE_SOURCES", values = ["Tron_logic.c", "timer_ps/timer_ps.c", "display_ctrl/display_ctrl.c", "drawing.c", "dynclk/dynclk.c", "intc/intc.c", "main.c", "video_capture/video_capture.c"])

comp.set_app_config(key = "USER_COMPILE_SOURCES", values = ["Tron_logic.c", "timer_ps/timer_ps.c", "display_ctrl/display_ctrl.c", "drawing.c", "dynclk/dynclk.c", "intc/intc.c", "main.c", "video_capture/video_capture.c"])

comp.set_app_config(key = "USER_COMPILE_SOURCES", values = ["Tron_logic.c", "timer_ps/timer_ps.c", "display_ctrl/display_ctrl.c", "drawing.c", "dynclk/dynclk.c", "intc/intc.c", "main.c", "video_capture/video_capture.c"])

comp.set_app_config(key = "USER_COMPILE_SOURCES", values = ["Tron_logic.c", "timer_ps/timer_ps.c", "display_ctrl/display_ctrl.c", "drawing.c", "dynclk/dynclk.c", "intc/intc.c", "main.c", "video_capture/video_capture.c"])

comp.set_app_config(key = "USER_COMPILE_SOURCES", values = ["Tron_logic.c", "timer_ps/timer_ps.c", "display_ctrl/display_ctrl.c", "drawing.c", "dynclk/dynclk.c", "intc/intc.c", "main.c", "video_capture/video_capture.c"])

status = platform.build()

comp = client.get_component(name="app_component")
comp.build()

comp = client.get_component(name="app_component")
comp.set_app_config(key = "USER_COMPILE_SOURCES", values = ["Tron_logic.c", "timer_ps/timer_ps.c", "display_ctrl/display_ctrl.c", "drawing.c", "dynclk/dynclk.c", "intc/intc.c", "main.c", "video_capture/video_capture.c"])

vitis.dispose()

vitis.dispose()

