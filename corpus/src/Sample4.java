public class Sample4 {
    private final int value = 4;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample4().add(1));
    }
}
