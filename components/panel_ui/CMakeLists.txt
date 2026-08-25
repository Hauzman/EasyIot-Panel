idf_component_register(
    SRCS "panel_ui.c" "panel_ui_widgets.c" "panel_diagnostics_view.c"
         "panel_settings_view.c" "panel_dashboard_view.c"
         "panel_clock.c"
         "panel_devices_view.c"
         "panel_device_setup_view.c"
         "panel_feature_selector_view.c"
         "panel_feature_visual.c"
         "panel_theme.c" "panel_ui_policy.c"
         "dashboard_layout.c" "dashboard_model.c"
         "panel_startup.c" "panel_startup_view.c" "onofre_logo.c"
    INCLUDE_DIRS "include"
    REQUIRES easyiot_discovery easyiot_session lvgl panel_environment
             panel_storage panel_wifi)
