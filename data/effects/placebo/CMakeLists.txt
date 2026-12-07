# SPDX-License-Identifier: BSD-2-Clause
# SPDX-FileCopyrightText: D-Ogi

INSTALL (FILES

placebo_render.xml
placebo_shader.xml

DESTINATION ${KDE_INSTALL_DATADIR}${DATA_INSTALL_PREFIX}/effects)

INSTALL (FILES

ae_gaussian_blur.json
ae_hue_saturation.json
ae_glow.json
ae_optics_compensation.json
ae_noise_hls.json
ae_lumetri.json
ae_luma_key.json
ae_fill.json
ae_shift_channels.json
ae_curves.json
ae_tint.json
ae_ramp.json
ae_tile.json
ae_drop_shadow.json
ae_invert.json
ae_tritone.json
ae_sharpen.json
ae_threshold.json
ae_box_blur.json
ae_color_balance_hls.json
ae_fast_blur.json
ae_noise.json
ae_emboss.json
ae_minimax.json
ae_pro_levels.json
ae_turbulent_displace.json
ae_exposure.json
ae_photo_filter.json
ae_fractal_noise.json
ae_venetian_blinds.json
ae_wave_warp.json
ae_noise_alpha.json
ae_remove_color_matting.json
ae_median.json
ae_linear_wipe.json
ae_offset.json
ae_magnify.json
ae_easy_levels.json
ae_grid.json
ae_mosaic.json
ae_unmult.json
ae_brightness_contrast.json

DESTINATION ${KDE_INSTALL_DATADIR}${DATA_INSTALL_PREFIX}/effects/placebo)
