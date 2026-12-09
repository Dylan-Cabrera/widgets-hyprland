"""Crisp nearest-neighbor pixel-art sprite widget backed by Cairo."""

from __future__ import annotations

import cairo
import gi

gi.require_version("Gtk", "4.0")
from gi.repository import Gtk

from ..pokemon import SpriteImage


class PokemonSpriteWidget(Gtk.DrawingArea):
    """Renders a decoded SpriteImage with crisp integer/nearest-neighbor scaling."""

    def __init__(self, size: int = 48) -> None:
        super().__init__()
        self._size = size
        self._sprite: SpriteImage | None = None
        self._surface: cairo.ImageSurface | None = None
        self._pixel_buf: bytearray | None = None
        self._placeholder = "?"

        self.set_content_width(size)
        self.set_content_height(size)
        self.set_halign(Gtk.Align.CENTER)
        self.set_valign(Gtk.Align.CENTER)
        self.set_draw_func(self._on_draw)

    def set_sprite(
        self,
        sprite: SpriteImage | None,
        *,
        silhouette: bool = False,
        silhouette_rgb: tuple[int, int, int] = (78, 92, 122),
        placeholder: str = "?",
    ) -> None:
        self._placeholder = placeholder
        if sprite is None:
            self._sprite = None
            self._surface = None
            self._pixel_buf = None
            self.queue_draw()
            return

        effective = sprite.to_silhouette(rgb=silhouette_rgb) if silhouette else sprite
        buf = effective.to_cairo_argb32()
        stride = cairo.ImageSurface.format_stride_for_width(
            cairo.FORMAT_ARGB32, effective.width
        )
        surface = cairo.ImageSurface.create_for_data(
            buf, cairo.FORMAT_ARGB32, effective.width, effective.height, stride
        )
        self._sprite = effective
        self._pixel_buf = buf
        self._surface = surface
        self.queue_draw()

    def _on_draw(
        self,
        _area: Gtk.DrawingArea,
        cr: cairo.Context,
        width: int,
        height: int,
    ) -> None:
        if self._surface is None or self._sprite is None:
            self._draw_placeholder(cr, width, height)
            return

        sw = self._sprite.width
        sh = self._sprite.height
        if sw <= 0 or sh <= 0:
            return

        pad = 2.0
        avail_w = max(1.0, width - pad * 2)
        avail_h = max(1.0, height - pad * 2)
        raw_scale = min(avail_w / sw, avail_h / sh)

        # Prefer crisp integer scaling when it fills at least 60% of the slot
        int_scale = int(raw_scale)
        if int_scale >= 1 and (int_scale / raw_scale) >= 0.60:
            scale = float(int_scale)
        else:
            scale = raw_scale

        draw_w = sw * scale
        draw_h = sh * scale
        ox = round((width - draw_w) / 2.0)
        oy = round((height - draw_h) / 2.0)

        cr.save()
        cr.translate(ox, oy)
        cr.scale(scale, scale)
        pattern = cairo.SurfacePattern(self._surface)
        pattern.set_filter(cairo.FILTER_NEAREST)
        cr.set_source(pattern)
        cr.paint()
        cr.restore()

    def _draw_placeholder(
        self, cr: cairo.Context, width: int, height: int
    ) -> None:
        cx = width / 2.0
        cy = height / 2.0
        radius = min(width, height) * 0.40

        cr.save()
        cr.arc(cx, cy, radius, 0, 6.283185307)
        cr.set_source_rgba(0.45, 0.52, 0.68, 0.16)
        cr.fill_preserve()
        cr.set_source_rgba(0.55, 0.64, 0.82, 0.30)
        cr.set_line_width(1.2)
        cr.stroke()

        cr.select_font_face("Sans", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD)
        cr.set_font_size(max(12.0, min(width, height) * 0.36))
        extents = cr.text_extents(self._placeholder)
        tx = cx - (extents.width / 2.0 + extents.x_bearing)
        ty = cy - (extents.height / 2.0 + extents.y_bearing)
        cr.move_to(tx, ty)
        cr.set_source_rgba(0.75, 0.82, 0.96, 0.55)
        cr.show_text(self._placeholder)
        cr.restore()
