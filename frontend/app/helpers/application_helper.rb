module ApplicationHelper
  # What precedes the name of a record, so that the names taken from a
  # typedef or a declarator (see clang-struct's getRDName()) are not
  # mistaken for tags:
  #   struct foo                 (tag, also <anonymous> and <unnamed>)
  #   struct {…} foo             (struct { ... } foo;)
  #   typedef struct {…} foo     (typedef struct { ... } foo;)
  def record_prefix(type, name_kind)
    kind = type == 's' ? 'struct' : 'union'
    case name_kind
    when 'decl' then "#{kind} {…} "
    when 'typedef' then "typedef #{kind} {…} "
    else "#{kind} "
    end
  end

  def record_label(type, name, name_kind)
    record_prefix(type, name_kind) + name
  end

  def record_link(type, name, name_kind, path)
    safe_join([record_prefix(type, name_kind), link_to(name, path)])
  end

  def src_link_to(text, ver, file, line = 0)
    link = "https://git.kernel.org/pub/scm/linux/kernel/git/torvalds/linux.git/tree/#{file}"
    link << "?id=#{ver}" if ver
    link << "#n#{line}" if line && line > 0
    link_to(text, link)
  end

  def generate_order_button(symbol, name, order_dir)
    link_to(symbol, request.params.merge({order: name, order_dir: order_dir, page: nil}))
  end

  def generate_order_buttons(name)
    ret = name + ' ' <<
      generate_order_button('▲', name, 'asc') <<
      generate_order_button('▼', name, 'desc')
    ret.html_safe
  end
end
