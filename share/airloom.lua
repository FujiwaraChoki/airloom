-- Airloom handles the drop and spring animation inside the overlay.
hl.layer_rule({
  match = { namespace = "^airloom$" },
  no_anim = true,
  animation = "none",
  blur = true,
  ignore_alpha = 0.3,
})
o.window("^airloom$", { float = true })
