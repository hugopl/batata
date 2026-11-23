# Monkey patches not yet upstreamed goes here.
lib LibGtk
  fun gtk_widget_class_add_binding(widget_class : Void*, key_val : UInt32, mods : Int32,
                                   callback : ShortcutFunc, format_string : LibC::Char*, ...)
end

lib LibGdk
  fun gdk_clipboard_set_text(clipboard : Void*, text : LibC::Char*)
end

module GICrystal
  class ClosureDataManager
    # `deregister` is called from GObject destroy notifiers, which can run inside a GC finalizer (e.g. when a
    # finalized `Adw::TimedAnimation` releases its `Adw::CallbackAnimationTarget`). Boehm GC runs finalizers
    # inline during allocations, so if the hash below grows while registering a pointer, a finalizer could call
    # `deregister` in the middle of the resize and corrupt the hash, crashing the application.
    #
    # Disabling collection while the hash is mutated prevents finalizers from running at that point.
    def register(data : Pointer(Void)) : Pointer(Void)
      return data if data.null?

      GC.disable
      begin
        @closure_data[data] = @closure_data.fetch(data, 0) + 1
      ensure
        GC.enable
      end
      data
    end

    # Unlike the original implementation, never insert a key here, so this method never allocates and is safe to
    # run from a finalizer.
    def deregister(data : Pointer(Void)) : Nil
      count = @closure_data.fetch(data, 0) - 1
      if count <= 0
        @closure_data.delete(data)
      else
        @closure_data[data] = count
      end
    end
  end
end

module GLib
  class Variant
    # GVariant containers (tuples, arrays and dictionaries) aren't supported by the bindings yet.
    def child_value(index : Int) : Variant
      Variant.new(LibGLib.g_variant_get_child_value(self, index), :full)
    end

    # Looks up a value in a dictionary variant (`a{s*}`), nil if not found or not of the given type.
    def lookup_value(key : String, type : String? = nil) : Variant?
      expected_type = type ? GLib::VariantType.new(type).to_unsafe : Pointer(Void).null
      ptr = LibGLib.g_variant_lookup_value(self, key, expected_type)
      Variant.new(ptr, :full) unless ptr.null?
    end
  end
end

module Gio
  class PropertyAction
  end
end

module Adw
  class Dialog
    def self.new
      new(accessible_role: nil)
    end
  end
end

module Gdk
  class Clipboard
    def text=(text : String) : Nil
      LibGdk.gdk_clipboard_set_text(to_unsafe, text)
    end
  end
end

module Gtk
  class Widget
    # :ditto:
    def size_allocate(x : Int32, y : Int32, width : Int32, height : Int32, baseline : Int32)
      size_allocate(Gdk::Rectangle.new(x, y, width, height), baseline)
    end

    macro add_binding(key_val, mods, slot)
      def self._class_init(type_struct : Pointer(LibGObject::TypeClass), user_data : Pointer(Void)) : Nil
        previous_def
        callback = LibGtk::ShortcutFunc.new do |widget, args, user_data|
          retval = {{ @type }}.new(widget, :none).{{ slot }}
          GICrystal.to_c_bool(retval)
        end
        LibGtk.gtk_widget_class_add_binding(type_struct, {{ key_val }}, {{ mods }}, callback, nil)
      end
    end
  end

  class Popover
    def pointing_to=(rect : Gdk::Rectangle?) : Nil
      rect_ptr = if rect.nil?
                   Pointer(Void).null
                 else
                   rect.to_unsafe
                 end
      LibGtk.gtk_popover_set_pointing_to(to_unsafe, rect_ptr)
    end
  end
end

module Vte
  class Terminal
    def match_add_regex(pattern : String, flags : UInt32) : Int32
      error = Pointer(LibGLib::Error).null

      vte_regex = LibVte.vte_regex_new_for_match(pattern, pattern.bytesize, flags, pointerof(error))
      # Error check
      Vte.raise_gerror(error) unless error.null?

      LibVte.vte_terminal_match_add_regex(to_unsafe, vte_regex, 0)
    end
  end
end
