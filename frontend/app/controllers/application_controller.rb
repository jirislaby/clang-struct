class ApplicationController < ActionController::Base
  helper ApplicationHelper

  before_action :load_run

  def listing_limit
    return 200
  end

  private

  # The version (or sha if HEAD is not tagged) used in links to the sources.
  # The run table can be empty or missing (e.g. a DB filled without
  # run_commands).
  def load_run
    @run = Run.last
    @run_version = @run && (@run.version.presence || @run.sha.presence)
  rescue ActiveRecord::StatementInvalid
    @run = @run_version = nil
  end

  def current_page
    [params[:page].to_i, 0].max
  end
end
